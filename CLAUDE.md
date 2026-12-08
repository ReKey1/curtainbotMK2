# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

CurtainBot MARK2 is an ESP32-based automatic curtain controller written in Arduino C++. It controls two motorized curtains via an L298N motor driver with quadrature encoder feedback. Control is fully local: the ESP32 hosts a minimal touch-friendly web UI + JSON API on the LAN, gets wall-clock time from NTP (Japan Standard Time, set in `config.h`), and runs morning (half, then full open) / night (close) routines. Schedules and motor fault latches persist in flash; position calibration does not. There is no cloud dependency (the Arduino IoT Cloud integration was removed).

## Build & Upload

This is an Arduino project — there are no traditional build scripts. Compile and upload via:
- **Arduino IDE**: Open `firmware/curtainbot2_nov19a/curtainbot2_nov19a.ino`, select board `ESP32 DoiT DevKit V1`, and upload.
- **Arduino CLI**: `arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/curtainbot2_nov19a && arduino-cli upload -p <PORT> --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/curtainbot2_nov19a`
- **Serial monitor baud rate**: 115200
- Libraries: ESP32 core 3.x (`WebServer`, `Preferences`, `ledcAttach` API), ArduinoJson v7.
- **UI preview without flashing**: `python tools/mock_server.py` → http://localhost:8000 (`--lan` for phones). It serves `webpage.h` live from disk and simulates both curtains behind the same API; stdlib only. When `/status` or a command changes in firmware, update the mock to match.

Before building: copy `firmware/curtainbot2_nov19a/arduino_secrets.h.template` to `arduino_secrets.h` and fill in `SECRET_SSID` / `SECRET_OPTIONAL_PASS`. Timezone is set to JST in `config.h` (`GMT_OFFSET_SEC`).

## Architecture

### Active Sketch: `firmware/curtainbot2_nov19a/`

| File | Role |
|------|------|
| `curtainbot2_nov19a.ino` | Thin orchestrator: `setup()` = controlSetup → storageBegin → WiFi → NTP → web server; `loop()` = controlLoop → webUpdate → schedulerUpdate → storageUpdate. |
| `config.h` | Every tunable: HTTP port, WiFi timeout, NTP/timezone (JST), motor speed/ramp/direction flags, stall detection, calibration guards, go-to approach/brake/tolerance, fault guardrails, web polling cadence, routine staging, schedule defaults. No magic numbers elsewhere. |
| `control.h` | `Motor` class + two globals `motor1` / `motor2`, encoder ISRs, `controlSetup()`, `controlLoop()` (buttons + LEDs; LED blinks while faulted). **Placement**: `motorRight = motor1` (GPIO 16/17/5), `motorLeft = motor2` (GPIO 18/19/4) — user-facing code uses the `motorLeft`/`motorRight` aliases. |
| `scheduler.h` | NTP (`configTime`/`getLocalTime`) + `CurtainSchedule` morning/night. Morning: pre-stage at T−`ROUTINE_LEAD_MIN`, full open at T. Night: close at T only. Each fires once per matching minute. |
| `storage.h` | NVS (`Preferences`, namespace `curtainbot`): schedules (written only on change) + per-motor fault latch. Never calibration. |
| `commands.h` | Command registry: `COMMANDS[]` table of `{name, handler}`. Adding an action = one handler + one table row. `dispatchCommand()` returns OK / UNKNOWN / FAILED. |
| `webpage.h` | The PROGMEM control page (HTML/CSS/JS): window graphic (one center mullion) where each whole curtain is draggable (ghost follows the finger; one go-to on release; ghost held until /status confirms), big stacked per-side Open/Stop/Close, fault "Fixed it", auto-saving schedules. All commands go through a browser queue (serial, retried, latest-intent-per-curtain, Stop first, 8 s expiry); polling 250 ms busy / 1500 ms idle and yields to queued commands. |
| `webui.h` | `GET /`, `GET /status` (JSON schema documented at the top of the file), `POST /command`; `webUpdate()` serves every loop and drops sockets that send nothing within `WEB_CLIENT_STALL_MS` (the one-client WebServer would otherwise block 5 s on browser pre-connects). WiFi power-save is off (`WIFI_POWER_SAVE`). |
| `tools/mock_server.py` | Local preview server (see Build & Upload). |

Other folders: `docs/images/` (build photos used by the README), `MARK1/` (photos/videos of the previous MARK1 build — **not tracked by git**, do not delete).

### Motor State Machine

```
STOPPED ──open cmd──> MOVING_OPEN  ──stall at limit──> OPEN
STOPPED ──close cmd─> MOVING_CLOSED──stall at limit──> CLOSED
moveToPercent(pct) ──> MOVING_* ──slow zone, brake, settle, creep──> STOPPED
MOVING_* ──> MOTOR_MAX_RUN_MS or OVERTRAVEL_PCT exceeded ──> FAULT ──clear_fault_*──> STOPPED
```

- **Self-tuning stall detection**: after the ramp, each move ratchets up its own cruise rate (highest encoder delta per `STALL_CHECK_MS` window, normalized by the actual elapsed time so loop delays from web traffic can't inflate it — rises only, so a slipping belt can't drag it down); stall when the rate drops below `STALL_RATIO` of that cruise rate, never below the `STALL_MIN_TICKS` floor. During a go-to's slow approach both thresholds scale with PWM ÷ `MOTOR_SPEED`. Limits are inferred by stall, not switches.
- **Position tracking**: a full endpoint-to-endpoint travel measures `travelSpanTicks`; endpoint stalls re-anchor the tick position, so `positionPercent()` (0 = closed, 100 = open, -1 = uncalibrated) stays accurate. If a stall happens more than `ENDPOINT_TOLERANCE_PCT` from the expected endpoint, it is treated as an obstruction (state STOPPED, calibration untouched); a second stall in the same direction within `OBSTRUCTION_CONFIRM_TICKS` of the same spot is accepted as the real endpoint and re-anchors. Encoder direction is only learned from moves ≥ `CALIB_MIN_LEARN_TICKS`; every full endpoint-to-endpoint travel replaces the span.
- **Go-to**: same-direction retargets update the target in place (no ramp restart), so live dragging is smooth; 0/100 drive into the limit; Open/Close during a go-to continue to the endpoint. Approach slows over `GOTO_SLOW_ZONE_PCT`, active-brakes, settles, then creeps back at `GOTO_MIN_PWM` up to `GOTO_MAX_CORRECTIONS` times.
- **FAULT latch**: continuous drive > `MOTOR_MAX_RUN_MS` (RUNAWAY) or encoder > `OVERTRAVEL_PCT` past an end (OVERTRAVEL) → motor locked (refuses buttons/web/routines), anchor dropped, latch saved to NVS. `clear_fault_left/right` ("Fixed it") unlocks; one endpoint run re-anchors.
- **Calibration is RAM-only, not persisted**: it does not survive a reboot (deliberately — a full endpoint stall used to write to flash every time, which was more flash wear than the position data was worth). After every flash/reboot (or `recalibrate`), one full close then one full open teaches sign + span again.

### Routines

**Morning** runs in two stages: `ROUTINE_LEAD_MIN` minutes (default 5) before the set time the curtains open to `ROUTINE_MID_PCT` (default 50%), then fully open exactly at the set time (driving into the limit re-anchors position tracking). The pre-stage only opens (never closes to reach 50%) and is skipped when uncalibrated, already `OPEN`, moving, or faulted. **Night** just closes at the set time (no pre-stage). The main stage is skipped if already at the endpoint; faulted motors are skipped.

### Pin Map

| Signal | GPIO |
|--------|------|
| Motor1 (right curtain) IN1/IN2/EN | 16, 17, 5 |
| Motor2 (left curtain) IN1/IN2/EN | 18, 19, 4 |
| Encoder1 A/B | 32, 33 |
| Encoder2 A/B | 25, 26 |
| Button1 / Button2 | 21, 22 |
| LED1 / LED2 | 23, 27 |
| WiFi status LED | 2 |

### HTTP API

`POST /command` with JSON `{"cmd": "<name>", ...args}`; `GET /status` returns per-motor `{state, pos, target, fault, obst}`, schedules, `timeSynced`/`time` (schema at the top of `webui.h`).

| Command | Args | Action |
|---------|------|--------|
| `open_left` / `close_left` / `stop_left` | — | Drive/stop left curtain (same for `_right`, `_both`) |
| `goto_left` / `goto_right` / `goto_both` | `pos` 0-100 | Move to absolute position (needs calibration) |
| `set_morning` / `set_night` | `hour`, `min`, `enabled` | Configure schedules |
| `clear_fault_left` / `clear_fault_right` | — | "Fixed it": unlock a faulted motor |
| `recalibrate` | — | Forget span/position; next full close+open re-learns |

Physical buttons: press while moving stops; otherwise each press moves opposite to the last movement direction (always alternates). Ignored while that motor is faulted.
