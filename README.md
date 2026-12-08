<h1 align="center">CurtainBot Mark 2</h1>

<p align="center">
  <b>ESP32 firmware that motorizes two room curtains: encoder position tracking, no limit switches, a phone-friendly web UI, and no cloud.</b>
</p>

<p align="center">
  <a href="https://github.com/ReKey1/curtainbotMK2/actions/workflows/build.yml"><img src="https://github.com/ReKey1/curtainbotMK2/actions/workflows/build.yml/badge.svg" alt="Build firmware"></a>
  <img src="https://img.shields.io/badge/platform-ESP32-E7352C?logo=espressif&logoColor=white" alt="ESP32">
  <img src="https://img.shields.io/badge/language-C%2B%2B%20(Arduino)-00599C?logo=cplusplus&logoColor=white" alt="C++ (Arduino)">
  <img src="https://img.shields.io/badge/ArduinoJson-v7-1f6feb" alt="ArduinoJson v7">
  <img src="https://img.shields.io/badge/cloud-none-2ea44f" alt="No cloud">
</p>

<p align="center">
  <img src="docs/images/enclosure-installed.jpg" alt="CurtainBot installed on the curtain rail" height="420">
  &nbsp;&nbsp;
  <img src="docs/images/web-ui.png" alt="The web control page on a phone" height="420">
</p>

CurtainBot drives two curtains with DC gear motors through an L298N H-bridge. It finds the ends of the rail by detecting motor stalls in the quadrature-encoder signal, so the rail needs no limit switches. Once it has seen one full travel it knows where each curtain is, and you can send it to any position. The ESP32 serves its own control page and JSON API on the home network, gets the time over NTP, and runs a morning and a night routine.

This is the second hardware build. Early versions of this firmware were controlled through Arduino IoT Cloud. That has been replaced by a web server running on the device, so the system keeps working without an internet connection.

## Contents

- [Features](#features)
- [Engineering highlights](#engineering-highlights)
- [Architecture](#architecture)
- [Hardware](#hardware)
- [Getting started](#getting-started)
- [Web control and API](#web-control-and-api)
- [Motor state machine](#motor-state-machine)
- [Project structure](#project-structure)

## Features

- **Two independent curtains**, each with Open / Stop / Close and go-to-percent
- **Drag to position**: press a curtain in the on-screen window and slide it; the real curtain follows
- **Stall-based end detection** that tunes itself on every move, so the ends are found reliably whatever the belt tension
- **Absolute position tracking** from the encoders, re-anchored every time a curtain reaches an end
- **Scheduled routines**: in the morning the curtains open halfway 5 minutes early, then fully at the set time; at night they close. Schedules are kept in flash
- **Fault latch**: a motor that runs too long or past its end (for example, slipped off its pulley) locks itself until you confirm it is fixed, and stays locked through reboots
- **Physical buttons** and status LEDs, for when no phone is at hand
- **Fully local**: no accounts, no cloud, no app to install

## Engineering highlights

The more interesting problems in this project, and how they were solved:

| Problem | Approach |
|---|---|
| Finding the ends of travel without switches | Each move learns its own cruise rate: the highest encoder count per sample window, normalized by the real elapsed time. A stall is a drop below a fixed fraction of that rate. The learned rate can only rise, so a slipping belt can't lower the bar, and time normalization keeps a slow loop (heavy web traffic) from triggering a false stall. |
| Telling an obstruction from the end of the rail | A stall far from where the end should be is treated as an obstruction: the curtain stops and calibration is left alone. A second stall at the same spot in the same direction is accepted as the real end. |
| Stopping accurately at a target | The motor slows down over the last stretch, brakes actively, waits to settle, then creeps back at minimum PWM, with a bounded number of corrections. If a new target arrives in the same direction while moving, it is updated in place, so dragging feels smooth instead of restarting the ramp. |
| Not damaging anything when the mechanics fail | A run-time limit and an overtravel check move the motor to a `FAULT` state that is saved to NVS. Buttons, the web UI and schedules are all ignored until a person presses "Fixed it". |
| A one-client web server on a phone network | Browsers open spare connections that sit idle and block Arduino's synchronous `WebServer`. The firmware drops sockets that send nothing within a short window, and turns off Wi-Fi power saving. On the page, commands go through a queue: sent one at a time, retried, only the latest intent per curtain kept, Stop sent first, and anything stale dropped after 8 s. |
| Flash wear | Only schedules (written when they change) and fault latches are saved. Position calibration stays in RAM by design and is re-learned with one close + open after power-up. |
| Working on the UI without hardware | `tools/mock_server.py` serves the real `webpage.h` from disk and simulates both motors behind the same API, including faults, obstructions and reboots. CI starts it on every push. |

## Architecture

```mermaid
flowchart LR
    subgraph ESP32
        direction TB
        loop["loop()"] --> control["control.h<br/>Motor state machine,<br/>encoders, buttons, LEDs"]
        loop --> web["webui.h<br/>GET / · GET /status · POST /command"]
        loop --> sched["scheduler.h<br/>NTP + morning/night routines"]
        loop --> store["storage.h<br/>NVS: schedules, fault latches"]
        web --> cmds["commands.h<br/>command registry"]
        sched --> cmds
        cmds --> control
    end
    phone["Phone browser<br/>(webpage.h)"] <-- "JSON over HTTP" --> web
    control --> driver["L298N"] --> motors["2× DC motors"]
    motors -. "quadrature encoders" .-> control
    ntp["NTP server"] --> sched
```

All tuning values (speeds, ramps, stall thresholds, tolerances, timeouts, schedule defaults) are in `config.h`; no other file has magic numbers. Adding a command takes one handler and one row in the `COMMANDS[]` table.

## Hardware

<p align="center">
  <img src="docs/images/electronics-assembly.jpg" alt="Electronics assembly" width="560">
  &nbsp;
  <img src="docs/images/motor-detail.jpg" alt="Motor mounted in the curtain track" width="260">
</p>

The motors mount inside the curtain valance and drive the existing track. A custom 3D-printed enclosure at the end of the track holds the ESP32 and the L298N.

| Component | Details |
|-----------|---------|
| Microcontroller | ESP32 DoiT DevKit V1 |
| Motor driver | L298N dual H-bridge |
| Motors | 2× DC gear motors with quadrature encoders |
| Enclosure | Custom 3D-printed |
| Inputs | 2× momentary push buttons |
| Indicators | 2× motor status LEDs, 1× Wi-Fi LED |

<details>
<summary><b>Pin map</b></summary>

| Signal | GPIO |
|--------|------|
| Motor 1 (right curtain) IN1 / IN2 / EN | 16, 17, 5 |
| Motor 2 (left curtain) IN1 / IN2 / EN | 18, 19, 4 |
| Encoder 1 A / B | 32, 33 |
| Encoder 2 A / B | 25, 26 |
| Button 1 / Button 2 | 21, 22 |
| LED 1 / LED 2 | 23, 27 |
| Wi-Fi LED | 2 |

</details>

## Getting started

### Try the UI first, no hardware needed

```bash
python tools/mock_server.py      # then open http://localhost:8000   (--lan to test from a phone)
```

The mock server needs only the Python 3 standard library. It serves the real control page from `firmware/curtainbot2_nov19a/webpage.h` (edit it, then refresh) and simulates both curtains. A small dev toolbar lets you detach a motor, add an obstruction, or power-cycle the device.

### Flash the firmware

**Prerequisites:** [Arduino IDE 2.x](https://www.arduino.cc/en/software) or `arduino-cli`, the ESP32 core 3.x (**esp32 by Espressif** in Boards Manager), and the `ArduinoJson` v7 library.

1. **Clone**
   ```bash
   git clone https://github.com/ReKey1/curtainbotMK2.git
   cd curtainbotMK2
   ```
2. **Add your Wi-Fi credentials** (this file is gitignored)
   ```bash
   cp firmware/curtainbot2_nov19a/arduino_secrets.h.template \
      firmware/curtainbot2_nov19a/arduino_secrets.h
   ```
3. **Review `config.h`**: timezone (defaults to JST), motor speed and direction, stall detection, schedule defaults.
4. **Build and upload** in the Arduino IDE (board: **DOIT ESP32 DEVKIT V1**), or:
   ```bash
   arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/curtainbot2_nov19a
   arduino-cli upload  -p <PORT> --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/curtainbot2_nov19a
   ```
5. **Find the IP**: open the Serial Monitor at **115200 baud**; the device prints its address once it connects.
6. **Calibrate**: run one full **Close**, then one full **Open** on each curtain. This teaches each curtain its direction and travel span. Calibration is kept in RAM only, so repeat it after every power cycle or reflash.

## Web control and API

Open `http://<device-ip>/`. The page is built for phones: a window with both curtains drawn at their real positions. Press anywhere on a curtain and slide it; a translucent "ghost" shows where it is heading until the device confirms it got there. Below that are big Open / Stop / Close buttons for each side, the morning and night schedules (saved automatically half a second after you change them), and a Maintenance → Recalibrate button.

The page polls `/status` every 0.25 s while something is moving and every 1.5 s otherwise.

**Motor faults.** If a motor drives for 30 s (`MOTOR_MAX_RUN_MS`) without reaching an end, or its encoder runs a full travel past an end, it has probably slipped off its pulley. That motor locks in `FAULT`, its LED blinks, and everything except **Fixed it** is ignored, even after a reboot. After you press it, one full open or close restores position tracking.

### HTTP API

`POST /command` with a JSON body `{"cmd": "<name>", ...}`. `GET /status` returns each motor's `{state, pos, target, fault, obst}` plus the schedules and device time (the full schema is at the top of `webui.h`).

| Command | Args | Action |
|---------|------|--------|
| `open_left` / `close_left` / `stop_left` | — | Drive or stop the left curtain (also `_right`, `_both`) |
| `goto_left` / `goto_right` / `goto_both` | `pos` 0–100 | Move to an absolute position (needs calibration) |
| `set_morning` / `set_night` | `hour`, `min`, `enabled` | Configure a schedule |
| `clear_fault_left` / `clear_fault_right` | — | "Fixed it": unlock a faulted motor |
| `recalibrate` | — | Forget span and position; the next full close + open re-learns them |

```bash
curl -X POST http://<device-ip>/command -d '{"cmd":"goto_both","pos":50}'
```

## Motor state machine

```mermaid
stateDiagram-v2
    [*] --> STOPPED
    STOPPED --> MOVING_OPEN: open
    STOPPED --> MOVING_CLOSED: close
    STOPPED --> MOVING_OPEN: goto (higher %)
    STOPPED --> MOVING_CLOSED: goto (lower %)
    MOVING_OPEN --> OPEN: stall at end
    MOVING_CLOSED --> CLOSED: stall at end
    MOVING_OPEN --> STOPPED: target reached / obstruction / stop
    MOVING_CLOSED --> STOPPED: target reached / obstruction / stop
    MOVING_OPEN --> FAULT: runaway / overtravel
    MOVING_CLOSED --> FAULT: runaway / overtravel
    FAULT --> STOPPED: "Fixed it"
    OPEN --> MOVING_CLOSED: close
    CLOSED --> MOVING_OPEN: open
```

**Go-to** slows down over the last `GOTO_SLOW_ZONE_PCT` of the move, brakes at the target, waits to settle, then creeps back up to `GOTO_MAX_CORRECTIONS` times if it is outside `GOTO_TOLERANCE_TICKS`. Serial prints the final error of every go-to, which helps when tuning.

**Stall detection** samples the encoder every `STALL_CHECK_MS`. During a go-to's slow approach, the thresholds scale with the reduced PWM, so a slow motor isn't mistaken for a stalled one. Endpoint stalls re-anchor the position and full travels re-measure the span, so tracking corrects itself while the device is powered.

## Project structure

```
curtainbotMK2/
├── .github/workflows/build.yml    # CI: compile firmware + smoke-test mock server
├── firmware/
│   └── curtainbot2_nov19a/        # The Arduino sketch
│       ├── curtainbot2_nov19a.ino # Thin orchestrator (setup/loop)
│       ├── config.h               # Every tunable in one place
│       ├── control.h              # Motor class, encoder ISRs, buttons, LEDs
│       ├── scheduler.h            # NTP + morning/night routines
│       ├── storage.h              # NVS: schedules + fault latches
│       ├── commands.h             # Command registry (one row per action)
│       ├── webpage.h              # The control page (HTML/CSS/JS in PROGMEM)
│       ├── webui.h                # HTTP server + JSON API
│       └── arduino_secrets.h.template
├── tools/
│   └── mock_server.py             # Local UI preview + motor simulator
└── docs/images/                   # Photos and screenshots
```

