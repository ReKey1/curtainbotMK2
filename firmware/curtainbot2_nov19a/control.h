// ESP32 Automatic Curtain Controller - Object Oriented
// L298N Motor Driver + Quadrature Encoders
// Two independent motors with stall detection, closed-loop go-to-position,
// and runaway/overtravel fault latching.
#pragma once
#include "config.h"

// ========== PIN DEFINITIONS ==========
const int M1_IN1_PIN = 16;
const int M1_IN2_PIN = 17;
const int M1_EN_PIN  = 5;
const int M1_ENC_A   = 32;
const int M1_ENC_B   = 33;

const int M2_IN1_PIN = 18;
const int M2_IN2_PIN = 19;
const int M2_EN_PIN  = 4;
const int M2_ENC_A   = 25;
const int M2_ENC_B   = 26;

const int BTN1_PIN = 21;    // Button for motor 1
const int BTN2_PIN = 22;    // Button for motor 2
const int LED1_PIN = 23;    // LED indicator for motor 1
const int LED2_PIN = 27;    // LED indicator for motor 2

// ========== MOTOR CLASS ==========
class Motor {
public:
  enum State {
    STOPPED,
    MOVING_OPEN,
    MOVING_CLOSED,
    OPEN,      // Stalled while opening (reached open limit)
    CLOSED,    // Stalled while closing (reached closed limit)
    FAULT      // Latched hardware fault; refuses to move until clearFault()
  };

  // Stored as a byte in NVS (storage.h) — keep the numeric values stable.
  enum FaultReason : uint8_t {
    FAULT_NONE       = 0,
    FAULT_RUNAWAY    = 1,  // drove longer than MOTOR_MAX_RUN_MS without a stall
    FAULT_OVERTRAVEL = 2   // encoder ran far past an endpoint (spinning free)
  };

private:
  // Phases of a targeted (go-to) move. Endpoint moves stay in DRIVE.
  enum GotoPhase { GP_DRIVE, GP_BRAKE, GP_SETTLE };

  // Pin assignments
  int in1Pin, in2Pin, enPin;
  int encAPin, encBPin;
  int pwmChannel;

  // Encoder
  volatile long* encCountPtr;

  // PWM settings
  static const int PWM_FREQ = 20000;
  static const int PWM_RES = 8;

  // Movement settings
  int targetSpeed;              // 0-255
  int rampTimeMs;               // Time to ramp from 0 to targetSpeed

  // Stall detection settings
  unsigned long checkIntervalMs;
  int minTicksPerInterval;
  unsigned long stallTimeoutMs;

  // State variables
  State currentState;
  int currentPWM;
  long currentPosition;  // encoder count when last stopped

  // Ramping
  unsigned long rampStartTime;
  bool isRamping;

  // Stall detection
  unsigned long lastCheckTime;
  long lastCheckCount;
  unsigned long stallStartTime;

  // Direction mapping (flip via config.h MOTORx_REVERSED)
  int openDirection;   // 1 or -1
  int closeDirection;  // 1 or -1

  // Position calibration (learned from full travels; lives in RAM only —
  // a reboot forgets it and needs one full close + full open to re-learn).
  long travelSpanTicks;  // encoder ticks across full travel; 0 = not yet measured
  int  openSign;         // sign of encoder delta while opening; 0 = unknown
  bool anchorValid;      // closedAnchor can be trusted
  long closedAnchor;     // encoder count at the fully-closed position

  // Per-move bookkeeping
  long  moveStartCount;
  State moveStartState;  // state when the current/last move began
  unsigned long moveBeginMs;   // when the current command began (travel-time log)
  unsigned long driveStartMs;  // when the motor last started driving (runaway timer)
  bool  hasTarget;       // moving toward targetTicks instead of an endpoint
  long  targetTicks;     // go-to target, in ticks-from-closed
  GotoPhase gotoPhase;
  unsigned long phaseStartMs;
  bool  creeping;        // correction move at GOTO_MIN_PWM
  int   corrections;     // creep-back attempts used by the current go-to

  // Self-tuning stall baseline: highest normalized ticks-per-check-interval
  // seen at full PWM during the current move (ratchets up only)
  long moveMaxRate;

  // Obstruction self-heal: where the last out-of-tolerance stall happened
  bool obstValid;
  bool obstOpening;
  long obstEnc;
  bool lastStopObstructed;  // for the UI hint

  // Fault latch
  FaultReason fault;
  bool faultDirty;          // changed since storage.h last saved it

  // Direction of the last commanded movement (physical buttons alternate it)
  bool lastCommandedOpen;

public:
  Motor(int _in1, int _in2, int _en, int _encA, int _encB, int _pwmCh, volatile long* _encPtr)
    : in1Pin(_in1), in2Pin(_in2), enPin(_en),
      encAPin(_encA), encBPin(_encB), pwmChannel(_pwmCh),
      encCountPtr(_encPtr),
      targetSpeed(180), rampTimeMs(1000),
      checkIntervalMs(150), minTicksPerInterval(2), stallTimeoutMs(500),
      currentState(STOPPED), currentPWM(0), currentPosition(0),
      rampStartTime(0), isRamping(false),
      lastCheckTime(0), lastCheckCount(0), stallStartTime(0),
      openDirection(1), closeDirection(-1),
      travelSpanTicks(0), openSign(0), anchorValid(false), closedAnchor(0),
      moveStartCount(0), moveStartState(STOPPED), moveBeginMs(0), driveStartMs(0),
      hasTarget(false), targetTicks(0), gotoPhase(GP_DRIVE), phaseStartMs(0),
      creeping(false), corrections(0),
      moveMaxRate(0),
      obstValid(false), obstOpening(false), obstEnc(0), lastStopObstructed(false),
      fault(FAULT_NONE), faultDirty(false),
      lastCommandedOpen(false)
  {}

  void begin() {
    pinMode(in1Pin, OUTPUT);
    pinMode(in2Pin, OUTPUT);
    pinMode(enPin, OUTPUT);
    pinMode(encAPin, INPUT_PULLUP);
    pinMode(encBPin, INPUT_PULLUP);
    ledcAttach(enPin, PWM_FREQ, PWM_RES);  // ESP32 Arduino core 3.x API
    setMotorPWM(0);
    currentPosition = *encCountPtr;
  }

  // ===== Configuration Setters =====
  void setSpeed(int speed) { targetSpeed = constrain(speed, 0, 255); }
  void setRampTime(int ms) { rampTimeMs = ms; }
  void setStallCheckInterval(int ms) { checkIntervalMs = ms; }
  void setMinTicksPerInterval(int ticks) { minTicksPerInterval = ticks; }
  void setStallTimeout(int ms) { stallTimeoutMs = ms; }
  void reverseOpenDirection() { openDirection = -openDirection; }
  void reverseCloseDirection() { closeDirection = -closeDirection; }

  // ===== Movement Commands =====
  // All movement commands are refused while faulted.
  void moveOpen() {
    if (isFaulted()) return;
    if (currentState == MOVING_OPEN && gotoPhase == GP_DRIVE) {
      hasTarget = false;  // was a go-to: keep going, all the way to the limit
      creeping = false;
      return;
    }
    beginMove(false);
    startMovement();
    currentState = MOVING_OPEN;
    lastCommandedOpen = true;
  }

  void moveClosed() {
    if (isFaulted()) return;
    if (currentState == MOVING_CLOSED && gotoPhase == GP_DRIVE) {
      hasTarget = false;
      creeping = false;
      return;
    }
    beginMove(false);
    startMovement();
    currentState = MOVING_CLOSED;
    lastCommandedOpen = false;
  }

  // Move to an absolute position, 0 = closed .. 100 = open. Needs
  // calibration (one full close + full open). 0/100 drive into the limit
  // (re-anchoring position). Safe to call repeatedly while dragging: a new
  // target in the current direction just retargets without re-ramping.
  bool moveToPercent(float pct) {
    if (isFaulted() || !isCalibrated()) return false;
    if (pct <= 0.0f)   { moveClosed(); return true; }
    if (pct >= 100.0f) { moveOpen();   return true; }

    long target = (long)(pct / 100.0f * travelSpanTicks + 0.5f);
    long delta = target - positionTicks();
    corrections = 0;

    if (isMoving()) {
      bool sameDir = (delta > 0) ? (currentState == MOVING_OPEN)
                                 : (currentState == MOVING_CLOSED);
      bool inPlace = (gotoPhase == GP_DRIVE)
        ? (sameDir || labs(delta) <= GOTO_TOLERANCE_TICKS)
        : (labs(delta) <= slowZoneTicks());  // braking/settling: settle step corrects
      if (inPlace) {
        targetTicks = target;
        hasTarget = true;
        return true;
      }
    } else if (labs(delta) <= GOTO_TOLERANCE_TICKS) {
      return true;  // already there
    }

    beginMove(true);
    targetTicks = target;
    currentState = (delta > 0) ? MOVING_OPEN : MOVING_CLOSED;
    lastCommandedOpen = (delta > 0);
    startMovement();
    return true;
  }

  void stop() {
    setMotorPWM(0);
    isRamping = false;
    stallStartTime = 0;
    hasTarget = false;
    gotoPhase = GP_DRIVE;
    creeping = false;
    currentPosition = *encCountPtr;
    if (currentState != FAULT) currentState = STOPPED;
  }

  // ===== Fault latch =====
  bool isFaulted() const { return currentState == FAULT; }
  FaultReason getFault() const { return fault; }

  // "Fixed it": unlatch. Position stays untrusted (anchor was dropped at the
  // trip) but span/direction are kept, so one full open or close re-anchors.
  void clearFault() {
    if (!isFaulted()) return;
    currentState = STOPPED;
    fault = FAULT_NONE;
    faultDirty = true;
    Serial.println("Fault cleared");
  }

  // Boot: re-apply a latch saved by storage.h.
  void restoreFault(uint8_t reason) {
    if (reason == FAULT_RUNAWAY || reason == FAULT_OVERTRAVEL) {
      fault = (FaultReason)reason;
      currentState = FAULT;
    }
  }

  bool consumeFaultDirty() {
    bool d = faultDirty;
    faultDirty = false;
    return d;
  }

  // ===== Status Getters =====
  State getState() const { return currentState; }
  bool isMoving() const { return currentState == MOVING_OPEN || currentState == MOVING_CLOSED; }
  long getEncoderCount() const { return *encCountPtr; }
  bool lastMovedOpen() const { return lastCommandedOpen; }
  bool lastStopWasObstruction() const { return lastStopObstructed && currentState == STOPPED; }

  // ===== Position / Calibration =====
  bool isCalibrated() const { return travelSpanTicks > 0 && openSign != 0 && anchorValid; }

  // Live position in ticks from the closed endpoint (only meaningful when
  // anchorValid && openSign != 0). Not clamped.
  long positionTicks() const { return (*encCountPtr - closedAnchor) * (long)openSign; }

  // Live position, 0 = closed .. 100 = open; -1 when not calibrated.
  float positionPercent() const {
    if (!isCalibrated()) return -1.0f;
    float pct = 100.0f * (float)positionTicks() / (float)travelSpanTicks;
    return constrain(pct, 0.0f, 100.0f);
  }

  // Active go-to target in %, or -1 when not heading to a target.
  float targetPercent() const {
    if (!hasTarget || !isMoving() || !isCalibrated()) return -1.0f;
    return constrain(100.0f * (float)targetTicks / (float)travelSpanTicks, 0.0f, 100.0f);
  }

  long getTravelSpan() const { return travelSpanTicks; }
  int getOpenSign() const { return openSign; }

  // Forget everything (the "recalibrate" command). The next full close +
  // full open re-learns span, direction, and position.
  void clearCalibration() {
    travelSpanTicks = 0;
    openSign = 0;
    anchorValid = false;
    obstValid = false;
  }

  // ===== Main Update (call in loop) =====
  void update() {
    if (!isMoving()) return;
    unsigned long now = millis();

    // Go-to finish: brake, then settle, then measure / creep back.
    if (gotoPhase == GP_BRAKE) {
      if (now - phaseStartMs >= (unsigned long)GOTO_BRAKE_MS) {
        setMotorPWM(0);
        gotoPhase = GP_SETTLE;
        phaseStartMs = now;
      }
      return;
    }
    if (gotoPhase == GP_SETTLE) {
      if (now - phaseStartMs >= (unsigned long)GOTO_SETTLE_MS) finishOrCorrect(now);
      return;
    }

    // Guardrails: motor has probably slipped off its pulley.
    if (now - driveStartMs > MOTOR_MAX_RUN_MS) {
      trip(FAULT_RUNAWAY);
      return;
    }
    if (OVERTRAVEL_PCT > 0.0f && isCalibrated()) {
      long pos = positionTicks();
      long extra = (long)(travelSpanTicks * OVERTRAVEL_PCT / 100.0f);
      if (pos > travelSpanTicks + extra || pos < -extra) {
        trip(FAULT_OVERTRAVEL);
        return;
      }
    }

    // Go-to target reached? (checked even during ramp — short moves may
    // complete before the ramp does). Brake instead of coasting.
    if (hasTarget && isCalibrated()) {
      long pos = positionTicks();
      bool reached = (currentState == MOVING_OPEN) ? (pos >= targetTicks)
                                                   : (pos <= targetTicks);
      if (reached) {
        brake();
        gotoPhase = GP_BRAKE;
        phaseStartMs = now;
        return;
      }
    }

    // PWM: ramp up, then cap by the go-to approach profile.
    int pwm = targetSpeed;
    if (isRamping) {
      unsigned long elapsed = now - rampStartTime;
      if (elapsed >= (unsigned long)rampTimeMs) {
        isRamping = false;
        lastCheckTime = now;
        lastCheckCount = *encCountPtr;
        Serial.println("Ramp complete, stall detection active");
      } else {
        pwm = map(elapsed, 0, rampTimeMs, 0, targetSpeed);
      }
    }
    pwm = min(pwm, approachCap());
    if (pwm != currentPWM) {
      currentPWM = pwm;
      setMotorPWM(currentPWM * driveDirection());
    }
    if (isRamping) return;  // no stall detection during ramp

    // Stall detection (only after ramp)
    if (now - lastCheckTime >= checkIntervalMs) {
      long currentCount = *encCountPtr;
      unsigned long elapsed = now - lastCheckTime;
      // Normalize to ticks per nominal window: a loop delayed by web traffic
      // makes a longer window, which must not inflate the cruise baseline.
      long rate = labs(currentCount - lastCheckCount) * (long)checkIntervalMs / (long)elapsed;

      // Deliberately slower (go-to approach / creep): scale expectations.
      float pwmScale = (targetSpeed > 0) ? (float)currentPWM / (float)targetSpeed : 1.0f;
      if (pwmScale >= 1.0f && rate > moveMaxRate) moveMaxRate = rate;  // ratchet at full PWM only

      float threshold = fmaxf((float)minTicksPerInterval, STALL_RATIO * (float)moveMaxRate);
      if (pwmScale < 1.0f) threshold = fmaxf(1.0f, threshold * pwmScale);

      if ((float)rate < threshold) {
        if (stallStartTime == 0) {
          stallStartTime = now;
        } else if (now - stallStartTime >= stallTimeoutMs) {
          handleStall();
          return;
        }
      } else {
        stallStartTime = 0;
      }

      lastCheckCount = currentCount;
      lastCheckTime = now;
    }
  }

private:
  int driveDirection() const {
    return (currentState == MOVING_OPEN) ? openDirection : closeDirection;
  }

  long slowZoneTicks() const {
    return (long)(travelSpanTicks * GOTO_SLOW_ZONE_PCT / 100.0f);
  }

  // Max PWM allowed right now: full speed, except near a go-to target, where
  // it falls linearly with remaining distance down to GOTO_MIN_PWM.
  int approachCap() const {
    if (creeping) return GOTO_MIN_PWM;
    if (!hasTarget || !isCalibrated()) return 255;
    long zone = slowZoneTicks();
    long remaining = labs(targetTicks - positionTicks());
    if (zone <= 0 || remaining >= zone) return 255;
    return GOTO_MIN_PWM + (int)((long)(targetSpeed - GOTO_MIN_PWM) * remaining / zone);
  }

  void beginMove(bool targeted) {
    moveStartState = currentState;
    moveStartCount = *encCountPtr;
    moveBeginMs = millis();
    hasTarget = targeted;
    lastStopObstructed = false;
  }

  // Ramp up from zero in the direction of currentState (set by the caller
  // right after; driveDirection() is read on the first update()).
  void startMovement() {
    unsigned long now = millis();
    isRamping = true;
    rampStartTime = now;
    driveStartMs = now;
    currentPWM = -1;  // force a write on the first update()
    stallStartTime = 0;
    moveMaxRate = 0;  // re-learn the cruise rate for this move
    lastCheckTime = now;
    lastCheckCount = *encCountPtr;
    gotoPhase = GP_DRIVE;
    creeping = false;
  }

  // After a go-to brakes and settles: done if within tolerance, otherwise
  // creep back at GOTO_MIN_PWM (bounded attempts).
  void finishOrCorrect(unsigned long now) {
    long err = targetTicks - positionTicks();
    if (labs(err) <= GOTO_TOLERANCE_TICKS || corrections >= GOTO_MAX_CORRECTIONS) {
      Serial.print("Go-to done, error ");
      Serial.print(err);
      Serial.print(" ticks (");
      Serial.print(100.0f * (float)err / (float)travelSpanTicks, 1);
      Serial.print("%) after ");
      Serial.print(corrections);
      Serial.println(" correction(s)");
      gotoPhase = GP_DRIVE;
      creeping = false;
      hasTarget = false;
      currentState = STOPPED;
      currentPosition = *encCountPtr;
      return;
    }
    corrections++;
    currentState = (err > 0) ? MOVING_OPEN : MOVING_CLOSED;
    lastCommandedOpen = (err > 0);
    gotoPhase = GP_DRIVE;
    creeping = true;
    isRamping = false;
    driveStartMs = now;
    stallStartTime = 0;
    lastCheckTime = now;
    lastCheckCount = *encCountPtr;
    currentPWM = GOTO_MIN_PWM;
    setMotorPWM(currentPWM * driveDirection());
  }

  void trip(FaultReason reason) {
    setMotorPWM(0);
    isRamping = false;
    hasTarget = false;
    gotoPhase = GP_DRIVE;
    creeping = false;
    currentState = FAULT;
    fault = reason;
    faultDirty = true;
    anchorValid = false;  // the encoder no longer tracks the curtain
    obstValid = false;
    currentPosition = *encCountPtr;
    Serial.println(reason == FAULT_RUNAWAY
      ? "FAULT: ran too long without reaching a limit (off the pulley?) - motor locked"
      : "FAULT: encoder overtravel (spinning free?) - motor locked");
  }

  // Stall confirmed: decide endpoint vs obstruction, learn calibration,
  // re-anchor position tracking.
  void handleStall() {
    setMotorPWM(0);
    bool opening = (currentState == MOVING_OPEN);
    long enc = *encCountPtr;
    isRamping = false;
    creeping = false;
    gotoPhase = GP_DRIVE;

    // With a trusted position, a stall far from the expected end of travel is
    // an obstruction, not the limit — unless it's the second stall in a row at
    // the same spot in the same direction, which means the reading drifted.
    if (isCalibrated()) {
      float pct = positionPercent();
      float expected = opening ? 100.0f : 0.0f;
      if (fabsf(pct - expected) > ENDPOINT_TOLERANCE_PCT) {
        bool repeat = obstValid && obstOpening == opening &&
                      labs(enc - obstEnc) <= OBSTRUCTION_CONFIRM_TICKS;
        if (!repeat) {
          obstValid = true;
          obstOpening = opening;
          obstEnc = enc;
          lastStopObstructed = true;
          currentState = STOPPED;
          hasTarget = false;
          currentPosition = enc;
          Serial.println("Stall mid-travel (obstruction?) - stopped; same command again accepts it as the limit");
          return;
        }
        Serial.println("Repeated stall at the same spot - accepting it as the limit, re-anchoring");
      }
    }
    obstValid = false;
    lastStopObstructed = false;

    // Endpoint reached. Learn which way the encoder counts when opening —
    // only from a real move, never from a push against an already-reached limit.
    if (openSign == 0 && labs(enc - moveStartCount) >= CALIB_MIN_LEARN_TICKS) {
      int travelSign = (enc > moveStartCount) ? 1 : -1;
      openSign = opening ? travelSign : -travelSign;
    }

    // A full endpoint-to-endpoint travel re-measures the span (replacing the
    // old value). Ignore suspiciously short measurements.
    if (!hasTarget && openSign != 0 && moveStartState == (opening ? CLOSED : OPEN)) {
      long measured = labs(enc - moveStartCount);
      if (measured >= CALIB_MIN_LEARN_TICKS && (travelSpanTicks == 0 || measured > travelSpanTicks / 2)) {
        travelSpanTicks = measured;
        Serial.print("Travel span calibrated: ");
        Serial.print(travelSpanTicks);
        Serial.print(" ticks, full travel took ");
        Serial.print(millis() - moveBeginMs);
        Serial.println(" ms");
      }
    }

    // Re-anchor position tracking at this endpoint (kills accumulated drift).
    if (opening) {
      currentState = OPEN;
      if (openSign != 0 && travelSpanTicks > 0) {
        closedAnchor = enc - openSign * travelSpanTicks;
        anchorValid = true;
      }
      Serial.println("OPEN limit reached");
    } else {
      currentState = CLOSED;
      closedAnchor = enc;
      anchorValid = true;
      Serial.println("CLOSED limit reached");
    }
    hasTarget = false;
    currentPosition = enc;
  }

  // Active brake: both inputs HIGH with enable on shorts the motor terminals.
  void brake() {
    digitalWrite(in1Pin, HIGH);
    digitalWrite(in2Pin, HIGH);
    ledcWrite(enPin, 255);
    currentPWM = 0;
  }

  void setMotorPWM(int speedSigned) {
    // speedSigned: -255 to 255
    int pwm = abs(speedSigned);
    if (pwm > 255) pwm = 255;

    if (speedSigned > 0) {
      digitalWrite(in1Pin, HIGH);
      digitalWrite(in2Pin, LOW);
    } else if (speedSigned < 0) {
      digitalWrite(in1Pin, LOW);
      digitalWrite(in2Pin, HIGH);
    } else {
      digitalWrite(in1Pin, LOW);
      digitalWrite(in2Pin, LOW);
    }

    ledcWrite(enPin, pwm);
  }
};

// ========== GLOBAL ENCODER VARIABLES ==========
volatile long encCount1 = 0;
volatile long encCount2 = 0;

// ========== ENCODER ISRs ==========
void IRAM_ATTR isrEnc1() {
  bool b = digitalRead(M1_ENC_B);
  if (b) encCount1++; else encCount1--;
}

void IRAM_ATTR isrEnc2() {
  bool b = digitalRead(M2_ENC_B);
  if (b) encCount2++; else encCount2--;
}

// ========== MOTOR INSTANCES ==========
Motor motor1(M1_IN1_PIN, M1_IN2_PIN, M1_EN_PIN, M1_ENC_A, M1_ENC_B, 0, &encCount1);
Motor motor2(M2_IN1_PIN, M2_IN2_PIN, M2_EN_PIN, M2_ENC_A, M2_ENC_B, 1, &encCount2);

// Physical placement: motor1 drives the RIGHT curtain, motor2 the LEFT.
// Everything user-facing (web commands, routines) uses these aliases.
Motor& motorRight = motor1;
Motor& motorLeft  = motor2;

// ========== SETUP ==========
void controlSetup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("Curtain Controller Starting...");

  pinMode(BTN1_PIN, INPUT_PULLUP);  // active LOW
  pinMode(BTN2_PIN, INPUT_PULLUP);
  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);
  digitalWrite(LED1_PIN, LOW);
  digitalWrite(LED2_PIN, LOW);

  motor1.begin();
  motor2.begin();

  // Direction mapping (flags in config.h; flip there if a motor runs backwards)
  if (MOTOR1_REVERSED) {
    motor1.reverseOpenDirection();
    motor1.reverseCloseDirection();
  }
  if (MOTOR2_REVERSED) {
    motor2.reverseOpenDirection();
    motor2.reverseCloseDirection();
  }

  // Tunables live in config.h
  for (Motor* m : { &motor1, &motor2 }) {
    m->setSpeed(MOTOR_SPEED);
    m->setRampTime(MOTOR_RAMP_MS);
    m->setStallCheckInterval(STALL_CHECK_MS);
    m->setMinTicksPerInterval(STALL_MIN_TICKS);
    m->setStallTimeout(STALL_TIMEOUT_MS);
  }

  attachInterrupt(digitalPinToInterrupt(M1_ENC_A), isrEnc1, RISING);
  attachInterrupt(digitalPinToInterrupt(M2_ENC_A), isrEnc2, RISING);

  Serial.println("Ready!");
}

// ========== BUTTONS ==========
// Debounced physical button. On release: stop if moving; otherwise go the
// opposite way of the last movement, so every press alternates direction.
// Ignored while the motor is faulted (only the web UI's "Fixed it" clears it).
struct Button {
  int pin;
  bool stable = HIGH;
  bool reading = HIGH;
  unsigned long lastChange = 0;
  bool pressed = false;

  void poll(Motor& m, const char* name, unsigned long now) {
    const unsigned long debounceMs = 20;
    bool cur = digitalRead(pin);
    if (cur != reading) {
      lastChange = now;
      reading = cur;
    }
    if (now - lastChange <= debounceMs || reading == stable) return;
    stable = reading;
    if (stable == LOW) {
      pressed = true;
      return;
    }
    if (!pressed) return;
    pressed = false;

    Serial.print(name);
    if (m.isFaulted()) {
      Serial.println(": faulted - press 'Fixed it' in the web UI");
    } else if (m.isMoving()) {
      m.stop();
      Serial.println(": stopped by button");
    } else if (m.lastMovedOpen()) {
      m.moveClosed();
      Serial.println(": closing");
    } else {
      m.moveOpen();
      Serial.println(": opening");
    }
  }
};

Button button1 = { BTN1_PIN };
Button button2 = { BTN2_PIN };

// LED: on while moving, blinking while faulted, off otherwise.
void updateMotorLed(int pin, const Motor& m, unsigned long now) {
  bool on = m.isFaulted() ? ((now / FAULT_BLINK_MS) % 2 == 0) : m.isMoving();
  digitalWrite(pin, on ? HIGH : LOW);
}

// ========== MAIN LOOP ==========
void controlLoop() {
  unsigned long now = millis();
  motor1.update();
  motor2.update();
  updateMotorLed(LED1_PIN, motor1, now);
  updateMotorLed(LED2_PIN, motor2, now);
  button1.poll(motor1, "Motor 1 (right)", now);
  button2.poll(motor2, "Motor 2 (left)", now);
}
