# AutoCurtain Mark 2

ESP32-powered automatic curtain controller. Controls two independent motorized curtains via an L298N motor driver using quadrature encoder feedback — no physical limit switches required. Fully local: the ESP32 hosts its own touch-friendly web UI + JSON API on your LAN, keeps time via NTP, and runs quiet morning/night routines.

<p align="center">
  <img src="docs/images/enclosure-installed.jpg" alt="AutoCurtain Mark 2 installed on curtain rail" width="500">
</p>

## Features

- **Dual independent motors** — open and close each curtain separately
- **Self-tuning stall detection** — each move learns its own healthy encoder rate, so end-of-travel is detected reliably regardless of belt tension; no limit switches
- **Absolute position tracking** — full travels calibrate the encoder span (persisted to flash), enabling "go to 50%" style commands from the web UI
- **Local web control** — minimal touch-first web page served from the ESP32; no cloud, no accounts
- **Scheduled routines** — morning opens halfway 5 minutes early, then fully at the set time; night just closes at the set time (NTP, Japan Standard Time; schedules saved to flash)
- **Physical button control** — debounced buttons; press stops a moving curtain, otherwise alternates direction
- **PWM ramp control** — smooth motor acceleration to reduce curtain jerk
- **LED status indicators** — per-motor movement feedback + WiFi connection status

## Hardware

<p align="center">
  <img src="docs/images/electronics-assembly.jpg" alt="Electronics assembly" width="650">
</p>

### Components

| Component | Details |
|-----------|---------|
| Microcontroller | ESP32 DoiT DevKit V1 |
| Motor driver | L298N dual H-bridge |
| Motors | 2× DC motors with quadrature encoders |
| Enclosure | Custom 3D-printed |
| Inputs | 2× momentary push buttons |
| Indicators | 2× motor status LEDs, 1× WiFi connection LED |

### Pin Map

| Signal | GPIO |
|--------|------|
| Motor 1 (right curtain) IN1 / IN2 / EN | 16, 17, 5 |
| Motor 2 (left curtain) IN1 / IN2 / EN | 18, 19, 4 |
| Encoder 1 A / B | 32, 33 |
| Encoder 2 A / B | 25, 26 |
| Button 1 / Button 2 | 21, 22 |
| LED 1 / LED 2 | 23, 27 |
| WiFi LED | 2 |

## Getting Started

### Prerequisites

- [Arduino IDE 2.x](https://www.arduino.cc/en/software) or Arduino CLI
- ESP32 board support (3.x) — install via Boards Manager: **esp32 by Espressif**
- Library (install via Library Manager): `ArduinoJson` (v7)

### Setup

**1. Clone the repository**
```bash
git clone https://github.com/yourusername/curtainbotMARK2.git
cd curtainbotMARK2
```

**2. Create your secrets file**
```bash
cp firmware/curtainbot2_nov19a/arduino_secrets.h.template \
   firmware/curtainbot2_nov19a/arduino_secrets.h
```
Edit `arduino_secrets.h` and fill in your WiFi SSID and password.

**3. Check the config**
All tuning lives in `firmware/curtainbot2_nov19a/config.h`: timezone (defaults to JST), motor speed/direction, stall detection, routine staging, schedule defaults.

**4. Open the sketch**
Open `firmware/curtainbot2_nov19a/curtainbot2_nov19a.ino` in Arduino IDE and select Tools → Board → ESP32 Arduino → **DOIT ESP32 DEVKIT V1**.

**5. Upload**
Connect the ESP32 via USB and click Upload. Open the Serial Monitor at **115200 baud** — the device prints its IP address once WiFi connects.

**6. Calibrate**
Run one full **Close**, then one full **Open** on each curtain (buttons or web UI). This teaches the firmware each curtain's travel span and direction; position tracking and go-to then work. Calibration lives in RAM only and does not survive a reboot — repeat this after every power cycle or reflash.

## Web Control

Browse to `http://<device-ip>/` for the control page. It is built for phones: a window with both curtains drawn at their real positions, which you move by pressing anywhere on a curtain and sliding (a translucent blue "ghost" with a dashed edge shows where it is heading until it arrives), plus big Open / Stop / Close buttons for each side. Below are the morning/night schedules (saved to flash) and a Maintenance → Recalibrate button.

Commands go through a queue in the page, sent one at a time and retried until the ESP32 answers, so a tap made while the connection is slow isn't lost. Only the latest move per curtain is kept, Stop jumps the queue, and anything undelivered after 8 s is dropped. The ghost curtain stays until the device confirms the move, and schedules save automatically about half a second after you change them (no Set button). The page checks `/status` every 0.25 s while something is happening and every 1.5 s otherwise. On the ESP32, `webUpdate()` drops connections that never send a request (phones open spare ones), Wi-Fi power saving is off, and the server answers every loop.

**Motor faults.** If a motor drives for `MOTOR_MAX_RUN_MS` (30 s) without reaching a limit, or its encoder runs a full travel past an end, it has probably slipped off its pulley. That motor locks in `FAULT`, its LED blinks, and buttons, web commands and routines are ignored, even after a reboot. Fix the hardware, then press **Fixed it** on the page. One full open or close then restores position tracking.

### Preview the UI without flashing

```bash
python tools/mock_server.py      # http://localhost:8000  (--lan to test from a phone)
```

The mock server serves `firmware/curtainbot2_nov19a/webpage.h` straight from disk (edit, then refresh) and simulates both curtains behind the same `/status` + `/command` API. A small dev toolbar lets you detach a motor (runaway fault), add an obstruction, or power-cycle. It needs only the Python 3 standard library; run `python tools/mock_server.py --help` for the options.

### HTTP API

`POST /command` with JSON `{"cmd": "<name>", ...}`; `GET /status` returns live state as JSON.

| Command | Args | Action |
|---------|------|--------|
| `open_left` / `close_left` / `stop_left` | — | Drive/stop the left curtain (same for `_right`, `_both`) |
| `goto_left` / `goto_right` / `goto_both` | `pos` 0–100 | Move to an absolute position (needs calibration) |
| `set_morning` / `set_night` | `hour`, `min`, `enabled` | Configure the schedules |
| `clear_fault_left` / `clear_fault_right` | — | "Fixed it": unlock a faulted motor |
| `recalibrate` | — | Forget span/position; next full close + open re-learns |

## Motor State Machine

```
STOPPED ──open cmd──▶ MOVING_OPEN  ──stall at limit──▶ OPEN
STOPPED ──close cmd─▶ MOVING_CLOSED──stall at limit──▶ CLOSED
moveToPercent(pct) ──▶ MOVING_* ──slow, brake, settle, creep──▶ STOPPED
MOVING_* ──ran > 30 s / overtravel──▶ FAULT ──"Fixed it"──▶ STOPPED
```

Go-to-position slows down inside the last `GOTO_SLOW_ZONE_PCT` of the move, brakes at the target, waits for the motor to settle, then creeps back (up to `GOTO_MAX_CORRECTIONS` tries) if it's outside `GOTO_TOLERANCE_TICKS`. Serial prints the final error of every go-to, which you can use to tune `GOTO_MIN_PWM` and the tolerance.

Stall detection samples the encoder every `STALL_CHECK_MS`. Each move ratchets up its own cruise rate (highest delta seen — it only rises, so a slipping belt can't drag it down); dropping below `STALL_RATIO` of that rate (never below the `STALL_MIN_TICKS` floor) marks the mechanical limit and locks the state to `OPEN`/`CLOSED`. Endpoint stalls also re-anchor position tracking, and full travels re-measure the span, so calibration self-corrects over time — but only within a single power-on session; it's not written to flash.

## Installation

<p align="center">
  <img src="docs/images/motor-detail.jpg" alt="Motor installed in curtain track" width="400">
</p>

The motor mounts inside the curtain valance and drives the existing curtain track directly. The 3D-printed enclosure houses the ESP32 and L298N and mounts at the end of the track.

## Project Structure

```
curtainbotMARK2/
├── firmware/
│   └── curtainbot2_nov19a/        # The sketch
│       ├── curtainbot2_nov19a.ino # Thin orchestrator (setup/loop)
│       ├── config.h               # Every tunable in one place
│       ├── control.h              # Motor class, encoder ISRs, button logic
│       ├── scheduler.h            # NTP + morning (half, then open) / night (close) routines
│       ├── storage.h              # Flash: schedules + fault latches (not calibration)
│       ├── commands.h             # Command registry (one row per action)
│       ├── webpage.h              # The control page (HTML/CSS/JS)
│       ├── webui.h                # HTTP API + idle/active serving cadence
│       └── arduino_secrets.h.template
├── tools/
│   └── mock_server.py             # Local UI preview (no flashing)
└── docs/
    └── images/
```

## Build via Arduino CLI

```bash
arduino-cli compile \
  --fqbn esp32:esp32:esp32doit-devkit-v1 \
  firmware/curtainbot2_nov19a

arduino-cli upload \
  -p <PORT> \
  --fqbn esp32:esp32:esp32doit-devkit-v1 \
  firmware/curtainbot2_nov19a
```
