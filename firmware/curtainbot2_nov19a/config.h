// config.h — Single source of truth for every tunable in the sketch.
// Change values here; no other file should contain magic numbers.
#pragma once
#include <Arduino.h>

// ===== Web server ==========================================================
const uint16_t HTTP_PORT = 80;

// ===== WiFi ================================================================
// How long setup() waits for WiFi before giving up and continuing.
// (Physical buttons keep working without WiFi; the radio retries in the
// background and the onboard LED shows connection state.)
const unsigned long WIFI_TIMEOUT_MS = 20000;

// ===== NTP / timezone ======================================================
// GMT_OFFSET_SEC is the UTC offset in seconds; DAYLIGHT_OFFSET_SEC is the DST
// correction when in effect. Japan (JST, UTC+9) has no daylight saving.
const char* const NTP_SERVER          = "pool.ntp.org";
const long        GMT_OFFSET_SEC      = 9 * 3600;  // Japan Standard Time
const int         DAYLIGHT_OFFSET_SEC = 0;

// ===== Motor tuning ========================================================
const int MOTOR_SPEED   = 180;   // PWM target, 0-255
const int MOTOR_RAMP_MS = 1000;  // ms to ramp from 0 to MOTOR_SPEED

// Physical mapping: motor1 (GPIO 16/17/5) drives the RIGHT curtain, motor2
// (GPIO 18/19/4) the LEFT — see the motorLeft/motorRight aliases in control.h.
// Flip a flag here if a motor runs backwards (open closes it).
const bool MOTOR1_REVERSED = false;  // right curtain
const bool MOTOR2_REVERSED = true;   // left curtain

// Stall detection (how the motors detect the curtain's end of travel).
// Self-tuning: after the ramp, each move learns its own healthy cruise rate —
// the highest encoder delta seen per STALL_CHECK_MS window. That baseline
// ratchets up only, so a belt slipping at the limit (slow but nonzero ticks)
// cannot drag the threshold down with it. A stall is declared when the rate
// drops below STALL_RATIO of the cruise rate — but never below the fixed
// STALL_MIN_TICKS floor — sustained for STALL_TIMEOUT_MS. Re-tunes on every
// move, absorbing day-to-day belt tension changes.
const int   STALL_CHECK_MS   = 30;    // how often to sample the encoder
const int   STALL_MIN_TICKS  = 15;    // threshold floor (also covers moves that start stalled)
const int   STALL_TIMEOUT_MS = 5;     // how long "slow" must persist to confirm
const float STALL_RATIO      = 0.5f;  // stall when rate < ratio * this move's cruise rate

// ===== Position tracking / calibration ======================================
// A stall this far (in % of travel) from the expected endpoint is treated as
// an obstruction (motor stops) instead of end-of-travel, so a jam can't
// corrupt the position calibration. If the NEXT move in the same direction
// stalls again within OBSTRUCTION_CONFIRM_TICKS of the same spot, that spot is
// accepted as the real endpoint and position tracking re-anchors there
// (self-heals a drifted reading: "press Close again if it's fully closed").
const float ENDPOINT_TOLERANCE_PCT    = 15.0f;
const int   OBSTRUCTION_CONFIRM_TICKS = 30;
// The encoder direction is only learned from a move that covered at least
// this many ticks (a Close pressed while already closed only jitters ±1-2
// ticks, which used to be able to learn an inverted direction).
const int   CALIB_MIN_LEARN_TICKS     = 50;

// ===== Go-to-position accuracy ==============================================
// Instead of cutting power at full speed (and coasting an unpredictable
// distance past the target), a go-to slows down inside the slow zone, brakes
// at the target, lets the motor settle, then creeps back if it's still off.
const float GOTO_SLOW_ZONE_PCT   = 10.0f; // start slowing this far (in % of travel) from target
const int   GOTO_MIN_PWM         = 90;    // slowest PWM that still moves the curtain (tune!)
const int   GOTO_BRAKE_MS        = 50;    // active brake (both L298N inputs HIGH) at the target
const int   GOTO_SETTLE_MS       = 150;   // wait for the motor to stop before measuring error
const int   GOTO_TOLERANCE_TICKS = 6;     // "close enough" window (also the already-there check)
const int   GOTO_MAX_CORRECTIONS = 2;     // creep-back attempts, so it can never oscillate

// ===== Hardware fault guardrails ============================================
// A motor that keeps running without stalling has probably slipped off its
// pulley (it spins freely, so the limit stall never comes). Either check
// latches the motor in FAULT — it refuses to move (buttons, web, routines)
// until "Fixed it" is pressed in the web UI. The latch survives reboots.
const unsigned long MOTOR_MAX_RUN_MS = 30000;  // continuous drive time limit (must exceed a normal full travel)
// When calibrated: trip if the encoder runs this far (in % of travel) past
// either endpoint. Generous because position readings aren't precise yet.
const float OVERTRAVEL_PCT = 100.0f;           // 0 disables the check
const unsigned long FAULT_BLINK_MS = 250;      // motor LED blink rate while faulted

// ===== Web server responsiveness ===========================================
// The ESP32 WebServer serves one client at a time and would wait up to 5 s
// for a connection that never sends a request (phone browsers open spare
// "pre-connect" sockets; aborted fetches leave others). Such a socket blocks
// every other request, so webUpdate() drops it after WEB_CLIENT_STALL_MS.
const unsigned long WEB_CLIENT_STALL_MS = 400;
// WiFi modem power-save adds ~100-300 ms to every request; keep it off.
const bool WIFI_POWER_SAVE = false;

// ===== Routine staging ======================================================
// Morning routine: ROUTINE_LEAD_MIN minutes before the set time the curtains
// open to ROUTINE_MID_PCT, then fully open exactly at the set time. The
// pre-stage needs position calibration (one full close + full open);
// uncalibrated motors skip it and just do the full move at the set time.
// The night routine just closes at the set time.
const int ROUTINE_LEAD_MIN = 5;   // minutes before the set time for the half move
const int ROUTINE_MID_PCT  = 50;  // where the pre-stage parks the curtains (% open)

// ===== Schedule defaults (first boot only; the web UI changes are saved to flash)
const int  DEFAULT_MORNING_HOUR    = 7;
const int  DEFAULT_MORNING_MIN     = 30;
const bool DEFAULT_MORNING_ENABLED = false;

const int  DEFAULT_NIGHT_HOUR      = 22;
const int  DEFAULT_NIGHT_MIN       = 0;
const bool DEFAULT_NIGHT_ENABLED   = false;
