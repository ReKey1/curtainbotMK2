#!/usr/bin/env python3
"""Local preview server for the CurtainBot web UI: no compile, no flash.

    python tools/mock_server.py            # then open http://localhost:8000
    python tools/mock_server.py --lan      # reachable from a phone on the LAN

GET / re-reads firmware/curtainbot2_nov19a/webpage.h on every request and
serves the HTML between its rawliteral markers, so edit + refresh shows the
change. /status and /command mimic the firmware's JSON API (see the comment
at the top of webui.h) with two simulated curtains. A dev toolbar (mock only)
is injected to simulate faults, obstructions, and reboots.

Python 3 standard library only. Simulation is approximate: it exists to
exercise the UI, not to model the motors exactly.
"""
import argparse
import json
import random
import re
import threading
import time
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PAGE_H = Path(__file__).resolve().parent.parent / "firmware" / "curtainbot2_nov19a" / "webpage.h"

# Mirrors config.h where it matters to the UI.
RAMP_S = 1.0
SLOW_ZONE_PCT = 10.0
MIN_SPEED_FRAC = 0.5          # GOTO_MIN_PWM / MOTOR_SPEED
TOLERANCE_PCT = 0.6           # ~GOTO_TOLERANCE_TICKS
MAX_CORRECTIONS = 2
BRAKE_S, SETTLE_S = 0.05, 0.15
ENDPOINT_TOLERANCE_PCT = 15.0
OVERTRAVEL_PCT = 100.0
WEB_IDLE_POLL_S, WEB_ACTIVE_HOLD_S = 0.5, 2.0

DEV_TOOLBAR = """
<div id="devbar" style="position:fixed;right:8px;bottom:8px;z-index:99;font:12px system-ui;
  background:#222;color:#eee;border-radius:10px;padding:8px;max-width:260px;opacity:.92">
  <b style="cursor:pointer" onclick="this.nextElementSibling.hidden=!this.nextElementSibling.hidden">
    mock dev tools ▾</b>
  <div style="display:grid;grid-template-columns:1fr 1fr;gap:4px;margin-top:6px">
    <button onclick="dev('sim_detach_left')">Detach L</button>
    <button onclick="dev('sim_detach_right')">Detach R</button>
    <button onclick="dev('sim_obstruct_left')">Obstruct L</button>
    <button onclick="dev('sim_obstruct_right')">Obstruct R</button>
    <button onclick="dev('sim_calibrate')">Calibrate both</button>
    <button onclick="dev('sim_reboot')">Power cycle</button>
  </div>
</div>
<style>#devbar button{min-height:28px;font-size:11px;border-radius:6px;background:#444;color:#eee}</style>
<script>function dev(c){fetch('/command',{method:'POST',body:JSON.stringify({cmd:c})});wake();}</script>
"""


class SimMotor:
    """One curtain. `pos` is the real curtain (0 closed .. 100 open); `enc`
    is what the encoder says, which drifts from pos when detached/slipping."""

    def __init__(self, name, travel_s, max_run_s):
        self.name = name
        self.travel_s = travel_s
        self.max_run_s = max_run_s
        self.pos = random.uniform(10, 40)
        self.enc = self.pos
        self.reset_runtime()
        self.fault = ""
        self.detached = False
        self.obstacle = None  # pct where the next move jams

    def reset_runtime(self):
        self.state = "STOPPED"
        self.anchored = False   # closed endpoint seen
        self.calibrated = False  # + full travel seen
        self.offset = 0.0        # enc - reading
        self.target = None
        self.phase = "DRIVE"     # DRIVE / BRAKE / SETTLE
        self.phase_t = 0.0
        self.speed = 0.0         # current fraction of full speed
        self.creeping = False
        self.corrections = 0
        self.drive_start = 0.0
        self.move_start_state = "STOPPED"
        self.obst = False
        self.obst_spot = None

    # ---- readings --------------------------------------------------------
    def reading(self):
        return self.enc - self.offset

    def pos_json(self):
        if not self.calibrated:
            return -1
        return round(min(100.0, max(0.0, self.reading())))

    def to_json(self):
        moving = self.state.startswith("MOVING")
        return {
            "state": self.state,
            "pos": self.pos_json(),
            "target": round(self.target) if (self.target is not None and moving and self.calibrated) else -1,
            "fault": self.fault,
            "obst": self.obst and self.state == "STOPPED",
        }

    # ---- commands --------------------------------------------------------
    def _start(self, direction, target=None):
        self.move_start_state = self.state
        self.state = "MOVING_OPEN" if direction > 0 else "MOVING_CLOSED"
        self.target = target
        self.phase = "DRIVE"
        self.speed = 0.0
        self.creeping = False
        self.drive_start = time.monotonic()
        self.obst = False

    def move(self, opening):
        if self.state == "FAULT":
            return
        want = "MOVING_OPEN" if opening else "MOVING_CLOSED"
        if self.state == want and self.phase == "DRIVE":
            self.target = None
            self.creeping = False
            return
        self._start(1 if opening else -1)

    def goto(self, pct):
        if self.state == "FAULT" or not self.calibrated:
            return False
        if pct <= 0:
            self.move(False)
            return True
        if pct >= 100:
            self.move(True)
            return True
        delta = pct - self.reading()
        self.corrections = 0
        if self.state.startswith("MOVING"):
            same = (delta > 0) == (self.state == "MOVING_OPEN")
            in_place = (same or abs(delta) <= TOLERANCE_PCT) if self.phase == "DRIVE" else abs(delta) <= SLOW_ZONE_PCT
            if in_place:
                self.target = pct
                return True
        elif abs(delta) <= TOLERANCE_PCT:
            return True
        self._start(1 if delta > 0 else -1, pct)
        return True

    def stop(self):
        if self.state != "FAULT":
            self.state = "STOPPED"
        self.target = None
        self.phase = "DRIVE"
        self.speed = 0.0

    def trip(self, reason):
        self.state = "FAULT"
        self.fault = reason
        self.speed = 0.0
        self.target = None
        self.calibrated = False  # anchor dropped; mock keeps it simple
        self.anchored = False

    def clear_fault(self):
        if self.state == "FAULT":
            self.state = "STOPPED"
            self.fault = ""

    # ---- physics ---------------------------------------------------------
    def step(self, dt):
        now = time.monotonic()
        if not self.state.startswith("MOVING"):
            return
        opening = self.state == "MOVING_OPEN"
        d = 1 if opening else -1

        if self.phase == "BRAKE":
            if now - self.phase_t >= BRAKE_S:
                self.phase, self.phase_t = "SETTLE", now
            return
        if self.phase == "SETTLE":
            if now - self.phase_t >= SETTLE_S:
                self._finish_or_correct(now)
            return

        if now - self.drive_start > self.max_run_s:
            self.trip("RUNAWAY")
            return
        if self.calibrated and OVERTRAVEL_PCT > 0:
            r = self.reading()
            if r > 100 + OVERTRAVEL_PCT or r < -OVERTRAVEL_PCT:
                self.trip("OVERTRAVEL")
                return

        if self.target is not None and self.calibrated:
            if (self.reading() >= self.target) if opening else (self.reading() <= self.target):
                # coast a little before the brake bites
                coast = d * self.speed * (100 / self.travel_s) * 0.03
                self.pos = min(100, max(0, self.pos + coast))
                self.enc += coast
                self.speed = 0.0
                self.phase, self.phase_t = "BRAKE", now
                return

        # speed: ramp, then cap near a target
        cap = 1.0
        if self.creeping:
            cap = MIN_SPEED_FRAC
        elif self.target is not None:
            rem = abs(self.target - self.reading())
            if rem < SLOW_ZONE_PCT:
                cap = MIN_SPEED_FRAC + (1 - MIN_SPEED_FRAC) * rem / SLOW_ZONE_PCT
        self.speed = min(cap, self.speed + dt / RAMP_S)
        step = d * self.speed * (100 / self.travel_s) * dt

        self.enc += step
        if self.detached:
            return  # motor spins free; curtain doesn't move
        new_pos = self.pos + step
        jam = self.obstacle
        if jam is not None and min(self.pos, new_pos) <= jam <= max(self.pos, new_pos):
            self.enc += jam - new_pos
            self.pos = jam
            self._stall(opening)
            return
        if new_pos >= 100 or new_pos <= 0:
            limit = 100.0 if new_pos >= 100 else 0.0
            self.enc += limit - new_pos
            self.pos = limit
            self._stall(opening)
            return
        self.pos = new_pos

    def _finish_or_correct(self, now):
        err = self.target - self.reading()
        if abs(err) <= TOLERANCE_PCT or self.corrections >= MAX_CORRECTIONS:
            self.state = "STOPPED"
            self.target = None
            self.phase = "DRIVE"
            self.creeping = False
            return
        self.corrections += 1
        self.state = "MOVING_OPEN" if err > 0 else "MOVING_CLOSED"
        self.phase = "DRIVE"
        self.creeping = True
        self.speed = MIN_SPEED_FRAC
        self.drive_start = now

    def _stall(self, opening):
        self.speed = 0.0
        self.phase = "DRIVE"
        self.creeping = False
        if self.calibrated:
            expected = 100.0 if opening else 0.0
            if abs(min(100, max(0, self.reading())) - expected) > ENDPOINT_TOLERANCE_PCT:
                spot = (opening, round(self.enc, 1))
                if self.obst_spot != spot:
                    self.obst_spot = spot
                    self.obst = True
                    self.state = "STOPPED"
                    self.target = None
                    return
        self.obst_spot = None
        self.obst = False
        self.target = None
        if opening:
            self.state = "OPEN"
            if self.anchored and self.move_start_state == "CLOSED":
                self.calibrated = True
            if self.calibrated:
                self.offset = self.enc - 100.0
        else:
            self.state = "CLOSED"
            self.anchored = True
            self.offset = self.enc


class Sim:
    def __init__(self, args):
        self.lock = threading.Lock()
        self.left = SimMotor("left", args.travel_sec, args.max_run_sec)
        self.right = SimMotor("right", args.travel_sec, args.max_run_sec)
        self.sched = {"morning": {"h": 7, "m": 30, "on": False}, "night": {"h": 22, "m": 0, "on": False}}
        if args.calibrated:
            self.calibrate()
        threading.Thread(target=self._run, daemon=True).start()

    def calibrate(self):
        for m in (self.left, self.right):
            m.calibrated = m.anchored = True
            m.enc = m.pos
            m.offset = 0.0

    def _run(self):
        last = time.monotonic()
        while True:
            time.sleep(0.02)
            now = time.monotonic()
            with self.lock:
                self.left.step(now - last)
                self.right.step(now - last)
            last = now

    def status(self):
        with self.lock:
            return {
                "left": self.left.to_json(),
                "right": self.right.to_json(),
                "morning": dict(self.sched["morning"]),
                "night": dict(self.sched["night"]),
                "timeSynced": True,
                "time": datetime.now().strftime("%H:%M"),
            }

    def command(self, body):
        name = body.get("cmd", "")
        with self.lock:
            sides = {"left": [self.left], "right": [self.right], "both": [self.left, self.right]}
            m = re.fullmatch(r"(open|close|stop|goto|clear_fault|sim_detach|sim_obstruct)_(left|right|both)", name)
            if m:
                verb, targets = m.group(1), sides[m.group(2)]
                ok = True
                for t in targets:
                    if verb == "open":
                        t.move(True)
                    elif verb == "close":
                        t.move(False)
                    elif verb == "stop":
                        t.stop()
                    elif verb == "goto":
                        pos = body.get("pos", -1)
                        if not isinstance(pos, (int, float)) or not 0 <= pos <= 100:
                            return 400, {"error": "invalid arguments"}
                        ok = t.goto(float(pos)) and ok
                    elif verb == "clear_fault":
                        t.clear_fault()
                    elif verb == "sim_detach":
                        t.detached = not t.detached
                    elif verb == "sim_obstruct":
                        t.obstacle = None if t.obstacle is not None else (
                            t.pos + (15 if t.pos < 50 else -15))
                return (200, {"ok": True}) if ok else (400, {"error": "invalid arguments"})
            if name in ("set_morning", "set_night"):
                s = self.sched[name[4:]]
                h, mi, on = body.get("hour", s["h"]), body.get("min", s["m"]), body.get("enabled", s["on"])
                if not (0 <= h <= 23 and 0 <= mi <= 59):
                    return 400, {"error": "invalid arguments"}
                s.update(h=h, m=mi, on=bool(on))
                return 200, {"ok": True}
            if name == "recalibrate":
                for t in (self.left, self.right):
                    t.calibrated = t.anchored = False
                return 200, {"ok": True}
            if name == "sim_calibrate":
                self.calibrate()
                return 200, {"ok": True}
            if name == "sim_reboot":
                for t in (self.left, self.right):
                    fault = t.fault
                    t.reset_runtime()
                    if fault:  # fault latch survives reboots (NVS)
                        t.state, t.fault = "FAULT", fault
                return 200, {"ok": True}
        return 400, {"error": "unknown command"}


def load_page():
    text = PAGE_H.read_text(encoding="utf-8")
    m = re.search(r'R"rawliteral\((.*)\)rawliteral"', text, re.S)
    if not m:
        raise RuntimeError(f"rawliteral markers not found in {PAGE_H}")
    return m.group(1).replace("</body>", DEV_TOOLBAR + "</body>", 1)


def make_handler(sim, args):
    state = {"last_request": 0.0}
    cadence_lock = threading.Lock()

    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.0"  # one request per connection, like the ESP32

        def log_message(self, fmt, *a):
            if args.verbose:
                super().log_message(fmt, *a)

        def _cadence(self):
            # Mimic webUpdate(): while idle the ESP32 only looks for visitors
            # every 500 ms; a request then switches it to serving every loop.
            with cadence_lock:
                now = time.monotonic()
                if now - state["last_request"] > WEB_ACTIVE_HOLD_S:
                    time.sleep(random.uniform(0, WEB_IDLE_POLL_S))
                state["last_request"] = time.monotonic()
            if args.latency_ms:
                time.sleep(args.latency_ms / 1000)

        def _send(self, code, body, ctype="application/json"):
            data = body.encode() if isinstance(body, str) else json.dumps(body).encode()
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            self._cadence()
            if self.path == "/":
                try:
                    self._send(200, load_page(), "text/html; charset=utf-8")
                except Exception as e:  # show extraction errors in the browser
                    self._send(500, f"<pre>{e}</pre>", "text/html")
            elif self.path.startswith("/status"):
                self._send(200, sim.status())
            else:
                self._send(404, {"error": "not found"})

        def do_POST(self):
            self._cadence()
            if self.path != "/command":
                self._send(404, {"error": "not found"})
                return
            raw = self.rfile.read(int(self.headers.get("Content-Length", 0) or 0))
            try:
                body = json.loads(raw or b"{}")
            except json.JSONDecodeError:
                self._send(400, {"error": "bad json"})
                return
            if args.verbose or not str(body.get("cmd", "")).startswith("goto"):
                print("[cmd]", body)
            code, resp = sim.command(body)
            self._send(code, resp)

    return Handler


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=8000)
    ap.add_argument("--lan", action="store_true", help="bind 0.0.0.0 so other devices can connect")
    ap.add_argument("--travel-sec", type=float, default=12.0, help="full-travel time at full speed")
    ap.add_argument("--max-run-sec", type=float, default=30.0, help="runaway trip time (MOTOR_MAX_RUN_MS)")
    ap.add_argument("--latency-ms", type=float, default=15.0, help="extra per-request delay (ESP32-ish)")
    ap.add_argument("--calibrated", action="store_true", help="start with both curtains calibrated")
    ap.add_argument("--verbose", action="store_true", help="log every request")
    args = ap.parse_args()

    load_page()  # fail fast if webpage.h can't be parsed
    sim = Sim(args)
    host = "0.0.0.0" if args.lan else "127.0.0.1"
    server = ThreadingHTTPServer((host, args.port), make_handler(sim, args))
    print(f"CurtainBot mock serving {PAGE_H.name} at http://localhost:{args.port}  (Ctrl+C to stop)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
