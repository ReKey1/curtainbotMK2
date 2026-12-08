// webpage.h — The control page (HTML/CSS/JS), served by webui.h at GET /.
// Kept in its own file so tools/mock_server.py can serve it locally for
// UI work without compiling or flashing: it extracts the text between the
// rawliteral markers below. Edit, then refresh the browser.
#pragma once
#include <Arduino.h>

const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>CurtainBot</title>
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCA2NCA2NCI+PHJlY3Qgd2lkdGg9IjY0IiBoZWlnaHQ9IjY0IiByeD0iMTQiIGZpbGw9IiMwYTg0ZmYiLz48cmVjdCB4PSIxMyIgeT0iMTMiIHdpZHRoPSIxNiIgaGVpZ2h0PSIzOCIgcng9IjQiIGZpbGw9IiNmZmYiLz48cmVjdCB4PSIzNSIgeT0iMTMiIHdpZHRoPSIxNiIgaGVpZ2h0PSIzOCIgcng9IjQiIGZpbGw9IiNmZmYiLz48L3N2Zz4=">
<style>
  :root {
    --bg: #f2f2f7; --card: #fff; --text: #1c1c1e; --muted: #8e8e93; --line: #d1d1d6;
    --btn: #e5e5ea; --accent: #0a84ff; --ok: #34c759; --warn: #ff9500; --bad: #ff3b30;
    --fabric-a: #c9b8a3; --fabric-b: #b5a28b; --frame: #8a7a68;
    --sky-top: #9fd0ff; --sky-bot: #e8f4ff;
  }
  @media (prefers-color-scheme: dark) {
    :root {
      --bg: #000; --card: #1c1c1e; --text: #f2f2f7; --muted: #8e8e93; --line: #3a3a3c;
      --btn: #2c2c2e; --fabric-a: #6b5d4f; --fabric-b: #5a4e42; --frame: #4a4038;
      --sky-top: #1b2a4a; --sky-bot: #33456b;
    }
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body {
    font-family: system-ui, -apple-system, sans-serif;
    background: var(--bg); color: var(--text);
    max-width: 520px; margin: 0 auto; padding: 14px 14px 28px;
    -webkit-tap-highlight-color: transparent;
  }
  header { display: flex; align-items: center; margin: 4px 2px 12px; }
  h1 { font-size: 1.3rem; flex: 1; }
  .live { font-size: 0.8rem; color: var(--muted); display: flex; align-items: center; gap: 6px; }
  .dot { width: 9px; height: 9px; border-radius: 50%; background: var(--muted); }
  .dot.on { background: var(--ok); }
  .dot.off { background: var(--bad); }
  .card {
    background: var(--card); border-radius: 16px; padding: 14px;
    margin-bottom: 14px; box-shadow: 0 1px 3px rgba(0,0,0,0.08);
  }

  /* ---- Window + curtains ---- */
  .window {
    position: relative; aspect-ratio: 4 / 3; border-radius: 10px; overflow: hidden;
    background: linear-gradient(var(--sky-top), var(--sky-bot));
    border: 6px solid var(--frame); touch-action: none; user-select: none;
    -webkit-user-select: none; cursor: ew-resize;
  }
  .window::before, .window::after {  /* mullions */
    content: ""; position: absolute; background: var(--frame); opacity: 0.55;
  }
  .window::before { left: 50%; top: 0; bottom: 0; width: 4px; transform: translateX(-50%); }
  .window::after  { top: 55%; left: 0; right: 0; height: 4px; }
  .rod {
    position: absolute; top: 0; left: 0; right: 0; height: 9px; z-index: 3;
    background: linear-gradient(#5b4c3e, #3d3229);
  }
  .panel {
    position: absolute; top: 0; bottom: 0; z-index: 2;
    background:
      repeating-linear-gradient(90deg,
        var(--fabric-a) 0 7px, var(--fabric-b) 7px 11px, var(--fabric-a) 11px 16px);
    box-shadow: 0 0 10px rgba(0,0,0,0.25);
    transition: width 90ms linear;
  }
  .panel.left  { left: 0; }
  .panel.right { right: 0; }
  .panel.uncal {
    background:
      repeating-linear-gradient(45deg, var(--fabric-a) 0 8px, var(--fabric-b) 8px 16px);
    opacity: 0.75;
  }
  .panel.fault { background: repeating-linear-gradient(90deg, #c0574e 0 7px, #a5463e 7px 11px, #c0574e 11px 16px); }
  .grip {
    position: absolute; top: 50%; width: 20px; height: 56px; margin-top: -28px;
    border-radius: 10px; background: rgba(255,255,255,0.9);
    box-shadow: 0 1px 4px rgba(0,0,0,0.35); z-index: 4;
  }
  .grip::after {  /* grip lines */
    content: ""; position: absolute; left: 7px; right: 7px; top: 18px; bottom: 18px;
    border-left: 2px solid #999; border-right: 2px solid #999;
  }
  .panel.left  .grip { right: -10px; }
  .panel.right .grip { left: -10px; }
  .panel.uncal .grip, .panel.fault .grip { display: none; }
  .target {
    position: absolute; top: 9px; bottom: 0; width: 0; z-index: 5; display: none;
    border-left: 2px dashed var(--accent);
  }
  .target span {
    position: absolute; top: 10px; transform: translateX(-50%);
    background: var(--accent); color: #fff; font-size: 0.75rem; font-weight: 600;
    padding: 2px 7px; border-radius: 9px; white-space: nowrap;
  }

  /* ---- Per-curtain controls ---- */
  .sides { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; margin-top: 12px; }
  .side-top { display: flex; align-items: baseline; gap: 6px; margin-bottom: 8px; }
  .name { font-weight: 600; }
  .state { font-size: 0.85rem; color: var(--muted); }
  .state.moving { color: var(--warn); }
  .state.open { color: var(--ok); }
  .state.fault { color: var(--bad); font-weight: 700; }
  .pct { margin-left: auto; font-variant-numeric: tabular-nums; color: var(--muted); font-size: 0.9rem; }
  .btns { display: flex; gap: 6px; }
  button {
    flex: 1; min-height: 46px; font-size: 0.95rem; font-weight: 600; border: none;
    border-radius: 10px; background: var(--btn); color: var(--text);
    touch-action: manipulation; cursor: pointer;
  }
  button:active { opacity: 0.6; }
  .hint { font-size: 0.8rem; color: var(--muted); margin-top: 8px; line-height: 1.3; }
  .alert {
    background: rgba(255,59,48,0.12); color: var(--bad); border-radius: 10px;
    padding: 8px 10px; font-size: 0.82rem; line-height: 1.3;
  }
  .alert button { background: var(--bad); color: #fff; margin-top: 8px; width: 100%; }
  .hidden { display: none !important; }

  /* ---- Schedules ---- */
  .sched { display: flex; align-items: center; gap: 10px; flex-wrap: wrap; padding: 8px 0; }
  .sched + .sched { border-top: 1px solid var(--line); }
  .sched .what { flex: 1 1 140px; }
  .sched .desc { font-size: 0.78rem; color: var(--muted); }
  .sched .current { flex: 0 0 100%; color: var(--muted); font-size: 0.8rem; }
  input[type=time] {
    font-size: 1rem; padding: 8px; border: 1px solid var(--line); border-radius: 10px;
    background: inherit; color: inherit;
  }
  input[type=checkbox] { width: 24px; height: 24px; }
  .sched button { flex: 0 0 64px; }
  details summary { cursor: pointer; color: var(--muted); font-size: 0.9rem; }
  details button { margin-top: 10px; width: 100%; }
  footer { text-align: center; color: var(--muted); font-size: 0.8rem; margin-top: 4px; }
</style>
</head>
<body>
<header>
  <h1>CurtainBot</h1>
  <span class="live"><span class="dot" id="dot"></span><span id="live">connecting…</span></span>
</header>

<div class="card">
  <div class="window" id="window">
    <div class="rod"></div>
    <div class="panel left" id="left-panel"><div class="grip"></div></div>
    <div class="panel right" id="right-panel"><div class="grip"></div></div>
    <div class="target" id="left-target"><span></span></div>
    <div class="target" id="right-target"><span></span></div>
  </div>

  <div class="sides">
    <div id="left-side">
      <div class="side-top">
        <span class="name">Left</span><span class="state" id="left-state">–</span>
        <span class="pct" id="left-pct"></span>
      </div>
      <div class="btns" id="left-btns">
        <button onclick="cmd('open_left')">Open</button>
        <button onclick="cmd('stop_left')">Stop</button>
        <button onclick="cmd('close_left')">Close</button>
      </div>
      <div class="alert hidden" id="left-alert">
        <span id="left-alert-text"></span>
        <button onclick="fixedIt('left')">Fixed it</button>
      </div>
      <div class="hint" id="left-hint"></div>
    </div>
    <div id="right-side">
      <div class="side-top">
        <span class="name">Right</span><span class="state" id="right-state">–</span>
        <span class="pct" id="right-pct"></span>
      </div>
      <div class="btns" id="right-btns">
        <button onclick="cmd('open_right')">Open</button>
        <button onclick="cmd('stop_right')">Stop</button>
        <button onclick="cmd('close_right')">Close</button>
      </div>
      <div class="alert hidden" id="right-alert">
        <span id="right-alert-text"></span>
        <button onclick="fixedIt('right')">Fixed it</button>
      </div>
      <div class="hint" id="right-hint"></div>
    </div>
  </div>
</div>

<div class="card">
  <div class="sched">
    <div class="what"><div class="name">Morning</div><div class="desc">Half open 5 min early, then fully open</div></div>
    <input type="time" id="morning-time">
    <input type="checkbox" id="morning-on">
    <button onclick="sendSched('morning')">Set</button>
    <div class="current" id="morning-current">Currently: --</div>
  </div>
  <div class="sched">
    <div class="what"><div class="name">Night</div><div class="desc">Closes at the set time</div></div>
    <input type="time" id="night-time">
    <input type="checkbox" id="night-on">
    <button onclick="sendSched('night')">Set</button>
    <div class="current" id="night-current">Currently: --</div>
  </div>
</div>

<div class="card">
  <details>
    <summary>Maintenance</summary>
    <div class="hint">Forget both curtains' learned travel. Afterwards run a full Close, then a full Open on each.</div>
    <button onclick="recalibrate()">Recalibrate</button>
  </details>
</div>

<footer id="footer">Device time: --</footer>

<script>
// ---- Polling policy -------------------------------------------------------
// Fast while the page is in use (dragging, just tapped something, or a curtain
// is moving); slow otherwise; paused while the tab is hidden. One request in
// flight at a time, so the real rate self-limits to what the ESP32 can serve.
const POLL_FAST_MS   = 33;    // ~30 Hz
const POLL_SLOW_MS   = 500;
const FAST_LINGER_MS = 2000;  // stay fast this long after the last input
const DRAG_SEND_MS   = 100;   // min gap between go-to commands while dragging

// Curtain geometry, in % of the window width: a fully open panel bunches to
// GATHERED_PCT; a closed one covers its half.
const GATHERED_PCT = 10, HALF_PCT = 50;

const SIDES = ['left', 'right'];
const $ = id => document.getElementById(id);
let status = null, lastInput = 0, timer = null, inflight = false;
let pollTimes = [];

const ui = {};
for (const s of SIDES) ui[s] = { dragging: false, val: null, sentVal: null, sending: false,
                                 lastSend: 0, pendingT: 0, pumpTimer: null };

// ---- Geometry ---------------------------------------------------------------
function widthFor(pos) { return GATHERED_PCT + (HALF_PCT - GATHERED_PCT) * (1 - pos / 100); }
function posFromX(side, clientX) {
  const r = $('window').getBoundingClientRect();
  let f = (clientX - r.left) / r.width * 100;
  if (side === 'right') f = 100 - f;
  const pos = 100 * (1 - (f - GATHERED_PCT) / (HALF_PCT - GATHERED_PCT));
  return Math.round(Math.min(100, Math.max(0, pos)));
}

// ---- Rendering --------------------------------------------------------------
const STATE_TEXT = { STOPPED: 'Stopped', MOVING_OPEN: 'Opening…', MOVING_CLOSED: 'Closing…',
                     OPEN: 'Open', CLOSED: 'Closed', FAULT: 'Fault' };
const FAULT_TEXT = {
  RUNAWAY: 'Motor ran too long without reaching the end. Check it is still on the pulley.',
  OVERTRAVEL: 'Motor turned far past the end of travel. Check it is still on the pulley.'
};

function displayTarget(side, m) {
  const u = ui[side];
  if (u.dragging) return u.val;
  if (m && m.target >= 0) return m.target;
  if (u.val !== null && performance.now() - u.pendingT < 1500) return u.val;  // command in flight
  return null;
}

function render() {
  for (const side of SIDES) {
    const m = status ? status[side] : null;
    const panel = $(side + '-panel'), tgt = $(side + '-target');
    const cal = m && m.pos >= 0, fault = m && m.state === 'FAULT';

    let shown = 50;
    if (cal) shown = m.pos;
    else if (m && m.state === 'OPEN') shown = 100;
    else if (m && m.state === 'CLOSED') shown = 0;
    panel.style.width = widthFor(shown) + '%';
    panel.classList.toggle('uncal', !!m && !cal && !fault);
    panel.classList.toggle('fault', !!fault);

    const t = (cal && !fault) ? displayTarget(side, m) : null;
    if (t !== null && Math.abs(t - shown) >= 1) {
      const edge = widthFor(t);
      tgt.style.left = (side === 'left' ? edge : 100 - edge) + '%';
      tgt.firstChild.textContent = '→ ' + t + '%';
      tgt.style.display = 'block';
    } else {
      tgt.style.display = 'none';
    }

    if (!m) continue;
    const st = $(side + '-state');
    st.textContent = STATE_TEXT[m.state] || m.state;
    st.className = 'state' + (m.state.startsWith('MOVING') ? ' moving' : '') +
                   (m.state === 'OPEN' ? ' open' : '') + (fault ? ' fault' : '');
    $(side + '-pct').textContent = cal ? m.pos + '%' : '';

    $(side + '-btns').classList.toggle('hidden', !!fault);
    $(side + '-alert').classList.toggle('hidden', !fault);
    if (fault) $(side + '-alert-text').textContent = FAULT_TEXT[m.fault] || 'Motor fault.';

    let hint = '';
    if (!fault && !cal) hint = 'Position unknown: run a full Close, then a full Open to enable dragging.';
    else if (m.obst) hint = 'Stopped early (obstruction?). If it is actually at the end, press the same button again.';
    $(side + '-hint').textContent = hint;
  }

  if (status) {
    updateSchedule('morning', status.morning);
    updateSchedule('night', status.night);
    $('footer').textContent = status.timeSynced ? 'Device time: ' + status.time : 'Device time: not synced';
  }
}

// Schedule inputs load once and are never overwritten by polls (a native time
// picker mid-edit doesn't reliably count as focused); "Currently" stays live.
const scheduleLoaded = { morning: false, night: false };
function pad(n) { return String(n).padStart(2, '0'); }
function updateSchedule(which, s) {
  $(which + '-current').textContent =
    'Currently: ' + pad(s.h) + ':' + pad(s.m) + (s.on ? ' · On' : ' · Off');
  if (scheduleLoaded[which]) return;
  $(which + '-time').value = pad(s.h) + ':' + pad(s.m);
  $(which + '-on').checked = s.on;
  scheduleLoaded[which] = true;
}

// ---- Polling ----------------------------------------------------------------
function anyMoving() {
  return !!status && SIDES.some(s => status[s].state.startsWith('MOVING'));
}
function wantFast() {
  return SIDES.some(s => ui[s].dragging) || anyMoving() ||
         performance.now() - lastInput < FAST_LINGER_MS;
}

async function poll() {
  const ctl = new AbortController();
  const to = setTimeout(() => ctl.abort(), 3000);
  try {
    const r = await fetch('/status', { cache: 'no-store', signal: ctl.signal });
    status = await r.json();
    setLive(true);
    render();
  } catch (e) {
    setLive(false);
  }
  clearTimeout(to);
}

function setLive(ok) {
  const now = performance.now();
  if (ok) pollTimes.push(now);
  pollTimes = pollTimes.filter(t => now - t < 1000);
  $('dot').className = 'dot ' + (ok ? 'on' : 'off');
  $('live').textContent = ok ? 'live · ' + pollTimes.length + ' Hz' : 'offline';
}

async function tick() {
  timer = null;
  if (document.hidden) return;
  inflight = true;
  await poll();
  inflight = false;
  schedule();
}
function schedule() {
  if (timer || inflight || document.hidden) return;
  timer = setTimeout(tick, wantFast() ? POLL_FAST_MS : POLL_SLOW_MS);
}
function wake() {
  lastInput = performance.now();
  if (timer) { clearTimeout(timer); timer = null; }
  if (!inflight) tick();
}
document.addEventListener('visibilitychange', () => { if (!document.hidden) wake(); });

// ---- Commands ---------------------------------------------------------------
async function send(obj) {
  try {
    await fetch('/command', { method: 'POST', headers: { 'Content-Type': 'application/json' },
                              body: JSON.stringify(obj) });
  } catch (e) {}
}
function cmd(c) {
  for (const s of SIDES) if (c.endsWith(s)) ui[s].val = null;  // drop stale drag target
  send({ cmd: c });
  wake();
}
function fixedIt(side) { send({ cmd: 'clear_fault_' + side }); wake(); }
function recalibrate() {
  if (confirm('Forget both curtains\' calibration?')) { send({ cmd: 'recalibrate' }); wake(); }
}
function sendSched(which) {
  const v = $(which + '-time').value;
  if (!v) return;
  const [h, m] = v.split(':').map(Number);
  send({ cmd: 'set_' + which, hour: h, min: m, enabled: $(which + '-on').checked });
  wake();
}

// ---- Dragging ---------------------------------------------------------------
// Go-to commands stream while dragging (throttled, one in flight, only on
// change); the firmware retargets in place, so the curtain follows the finger.
function pump(side) {
  const u = ui[side];
  if (u.sending || u.val === null || u.val === u.sentVal) return;
  const wait = DRAG_SEND_MS - (performance.now() - u.lastSend);
  if (wait > 0) {
    if (!u.pumpTimer) u.pumpTimer = setTimeout(() => { u.pumpTimer = null; pump(side); }, wait);
    return;
  }
  const v = u.val;
  u.sending = true;
  u.lastSend = performance.now();
  u.pendingT = u.lastSend;
  send({ cmd: 'goto_' + side, pos: v }).then(() => {
    u.sending = false;
    u.sentVal = v;
    u.pendingT = performance.now();
    pump(side);
  });
}

let dragSide = null;
const win = $('window');
win.addEventListener('pointerdown', e => {
  if (!status) return;
  const r = win.getBoundingClientRect();
  const side = (e.clientX - r.left < r.width / 2) ? 'left' : 'right';
  const m = status[side];
  if (m.pos < 0 || m.state === 'FAULT') return;  // uncalibrated / faulted: no dragging
  dragSide = side;
  win.setPointerCapture(e.pointerId);
  const u = ui[side];
  u.dragging = true;
  u.sentVal = null;
  u.val = posFromX(side, e.clientX);
  render();
  wake();
  pump(side);
});
win.addEventListener('pointermove', e => {
  if (!dragSide) return;
  ui[dragSide].val = posFromX(dragSide, e.clientX);
  lastInput = performance.now();
  render();
  pump(dragSide);
});
function endDrag() {
  if (!dragSide) return;
  const u = ui[dragSide];
  u.dragging = false;
  if (u.val <= 2) u.val = 0;        // snap: drive into the limit (re-anchors)
  else if (u.val >= 98) u.val = 100;
  pump(dragSide);
  dragSide = null;
  wake();
}
win.addEventListener('pointerup', endDrag);
win.addEventListener('pointercancel', endDrag);

render();
tick();
</script>
</body>
</html>
)rawliteral";
