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
<meta name="theme-color" content="#000000">
<meta name="apple-mobile-web-app-capable" content="yes">
<title>CurtainBot</title>
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCA2NCA2NCI+PHJlY3Qgd2lkdGg9IjY0IiBoZWlnaHQ9IjY0IiByeD0iMTQiIGZpbGw9IiMwYTg0ZmYiLz48cmVjdCB4PSIxMyIgeT0iMTMiIHdpZHRoPSIxNiIgaGVpZ2h0PSIzOCIgcng9IjQiIGZpbGw9IiNmZmYiLz48cmVjdCB4PSIzNSIgeT0iMTMiIHdpZHRoPSIxNiIgaGVpZ2h0PSIzOCIgcng9IjQiIGZpbGw9IiNmZmYiLz48L3N2Zz4=">
<style>
  :root {
    --bg: #f2f2f7; --card: #fff; --text: #1c1c1e; --muted: #8e8e93; --line: #d1d1d6;
    --btn: #e5e5ea; --accent: #0a84ff; --ok: #34c759; --warn: #ff9500; --bad: #ff3b30;
    --fabric-a: #c9b8a3; --fabric-b: #b5a28b; --hem: #9c8970; --frame: #8a7a68;
    --sky-top: #9fd0ff; --sky-bot: #e8f4ff;
    --open-bg: #d7f2dd; --open-fg: #1d7a35; --close-bg: #fadcda; --close-fg: #a92c22;
  }
  @media (prefers-color-scheme: dark) {
    :root {
      --bg: #000; --card: #1c1c1e; --text: #f2f2f7; --muted: #8e8e93; --line: #3a3a3c;
      --btn: #2c2c2e; --fabric-a: #6b5d4f; --fabric-b: #5a4e42; --hem: #463b31; --frame: #4a4038;
      --sky-top: #1b2a4a; --sky-bot: #33456b;
      --open-bg: #12351c; --open-fg: #6fdd8b; --close-bg: #3d1512; --close-fg: #ff7b72;
    }
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  html { -webkit-text-size-adjust: 100%; }
  body {
    font-family: system-ui, -apple-system, sans-serif; font-size: 17px;
    background: var(--bg); color: var(--text);
    max-width: 560px; margin: 0 auto;
    padding: max(12px, env(safe-area-inset-top)) 12px max(24px, env(safe-area-inset-bottom));
    -webkit-tap-highlight-color: transparent; touch-action: manipulation;
  }
  header { display: flex; align-items: center; margin: 4px 4px 12px; }
  h1 { font-size: 1.4rem; flex: 1; }
  .live { font-size: 0.85rem; color: var(--muted); display: flex; align-items: center; gap: 6px; }
  .dot { width: 10px; height: 10px; border-radius: 50%; background: var(--muted); }
  .dot.on { background: var(--ok); }
  .dot.off { background: var(--bad); }
  .card {
    background: var(--card); border-radius: 18px; padding: 14px;
    margin-bottom: 14px; box-shadow: 0 1px 3px rgba(0,0,0,0.08);
  }

  /* ---- Window + curtains (drag anywhere on a curtain's half) ---- */
  .window {
    position: relative; aspect-ratio: 1 / 1; max-height: 62vh; width: 100%;
    border-radius: 12px; overflow: hidden;
    background: linear-gradient(var(--sky-top), var(--sky-bot));
    border: 7px solid var(--frame);
    touch-action: none; user-select: none; -webkit-user-select: none;
  }
  @media (min-width: 600px) { .window { aspect-ratio: 4 / 3; } }
  .window::before {  /* center mullion */
    content: ""; position: absolute; left: 50%; top: 0; bottom: 0; width: 5px;
    transform: translateX(-50%); background: var(--frame); opacity: 0.6;
  }
  .rod {
    position: absolute; top: 0; left: 0; right: 0; height: 10px; z-index: 4;
    background: linear-gradient(#5b4c3e, #3d3229);
  }
  .panel, .ghost { position: absolute; top: 0; bottom: 0; }
  .panel {
    z-index: 2; cursor: grab;
    background: repeating-linear-gradient(90deg,
      var(--fabric-a) 0 9px, var(--fabric-b) 9px 14px, var(--fabric-a) 14px 20px);
    box-shadow: 0 0 12px rgba(0,0,0,0.3);
    transition: width 90ms linear, filter 120ms;
  }
  .panel.left  { left: 0;  border-right: 6px solid var(--hem); }
  .panel.right { right: 0; border-left: 6px solid var(--hem); }
  .panel.grabbed { filter: brightness(1.12); cursor: grabbing; }
  .panel.uncal {
    background: repeating-linear-gradient(45deg, var(--fabric-a) 0 9px, var(--fabric-b) 9px 18px);
    opacity: 0.75; cursor: default;
  }
  .panel.fault {
    background: repeating-linear-gradient(90deg, #c0574e 0 9px, #a5463e 9px 14px, #c0574e 14px 20px);
    cursor: default;
  }
  /* Where the curtain is heading: a translucent copy with a blue leading edge */
  .ghost {
    z-index: 3; display: none; pointer-events: none;
    background: rgba(10,132,255,0.16);
  }
  .ghost.left  { left: 0;  border-right: 3px dashed var(--accent); }
  .ghost.right { right: 0; border-left: 3px dashed var(--accent); }
  .ghost span {
    position: absolute; top: 18px; background: var(--accent); color: #fff;
    font-size: 0.9rem; font-weight: 700; padding: 4px 10px; border-radius: 12px; white-space: nowrap;
  }
  .ghost.left span  { right: 0; transform: translateX(50%); }
  .ghost.right span { left: 0; transform: translateX(-50%); }
  .drag-hint {
    position: absolute; bottom: 10px; left: 0; right: 0; z-index: 5; text-align: center;
    font-size: 0.8rem; color: #fff; text-shadow: 0 1px 3px rgba(0,0,0,0.6); pointer-events: none;
  }

  /* ---- Per-curtain controls ---- */
  .sides { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; margin-top: 14px; }
  .side-top { display: flex; align-items: baseline; gap: 6px; margin: 0 2px 8px; flex-wrap: wrap; }
  .name { font-weight: 700; font-size: 1.05rem; }
  .state { font-size: 0.9rem; color: var(--muted); }
  .state.moving { color: var(--warn); }
  .state.open { color: var(--ok); }
  .state.fault { color: var(--bad); font-weight: 700; }
  .pct { margin-left: auto; font-variant-numeric: tabular-nums; font-weight: 600; font-size: 1.05rem; }
  .btns { display: flex; flex-direction: column; gap: 8px; }
  button {
    min-height: 58px; font-size: 1.1rem; font-weight: 650; border: none;
    border-radius: 14px; background: var(--btn); color: var(--text);
    touch-action: manipulation; cursor: pointer; width: 100%;
  }
  button:active { transform: scale(0.97); opacity: 0.75; }
  .b-open  { background: var(--open-bg);  color: var(--open-fg); }
  .b-close { background: var(--close-bg); color: var(--close-fg); }
  .hint { font-size: 0.85rem; color: var(--muted); margin-top: 8px; line-height: 1.35; }
  .alert {
    background: rgba(255,59,48,0.12); color: var(--bad); border-radius: 14px;
    padding: 10px 12px; font-size: 0.9rem; line-height: 1.35;
  }
  .alert button { background: var(--bad); color: #fff; margin-top: 10px; }
  .hidden { display: none !important; }

  /* ---- Schedules ---- */
  .sched { padding: 10px 2px; }
  .sched + .sched { border-top: 1px solid var(--line); }
  .sched .desc { font-size: 0.85rem; color: var(--muted); margin: 2px 0 10px; }
  .sched .row { display: flex; align-items: center; gap: 10px; }
  .sched .current { color: var(--muted); font-size: 0.85rem; margin-top: 8px; }
  input[type=time] {
    flex: 1; min-width: 0; min-height: 52px; font-size: 1.15rem; padding: 8px 12px;
    border: 1px solid var(--line); border-radius: 14px; background: inherit; color: inherit;
  }
  .toggle { display: flex; align-items: center; gap: 6px; font-size: 0.95rem; color: var(--muted); }
  input[type=checkbox] { width: 30px; height: 30px; accent-color: var(--accent); }
  .sched button { width: 84px; flex: 0 0 84px; min-height: 52px; }
  details summary { cursor: pointer; color: var(--muted); padding: 6px 2px; }
  details button { margin-top: 10px; }
  footer { text-align: center; color: var(--muted); font-size: 0.85rem; margin-top: 4px; }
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
    <div class="panel left" id="left-panel"></div>
    <div class="panel right" id="right-panel"></div>
    <div class="ghost left" id="left-ghost"><span></span></div>
    <div class="ghost right" id="right-ghost"><span></span></div>
    <div class="drag-hint" id="drag-hint">Drag a curtain to move it</div>
  </div>

  <div class="sides">
    <div>
      <div class="side-top">
        <span class="name">Left</span><span class="state" id="left-state">–</span>
        <span class="pct" id="left-pct"></span>
      </div>
      <div class="btns" id="left-btns">
        <button class="b-open" onclick="cmd('open_left')">Open</button>
        <button onclick="cmd('stop_left')">Stop</button>
        <button class="b-close" onclick="cmd('close_left')">Close</button>
      </div>
      <div class="alert hidden" id="left-alert">
        <span id="left-alert-text"></span>
        <button onclick="fixedIt('left')">Fixed it</button>
      </div>
      <div class="hint" id="left-hint"></div>
    </div>
    <div>
      <div class="side-top">
        <span class="name">Right</span><span class="state" id="right-state">–</span>
        <span class="pct" id="right-pct"></span>
      </div>
      <div class="btns" id="right-btns">
        <button class="b-open" onclick="cmd('open_right')">Open</button>
        <button onclick="cmd('stop_right')">Stop</button>
        <button class="b-close" onclick="cmd('close_right')">Close</button>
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
    <div class="name">Morning</div>
    <div class="desc">Opens halfway 5 min early, then fully</div>
    <div class="row">
      <input type="time" id="morning-time">
      <label class="toggle"><input type="checkbox" id="morning-on">On</label>
      <button onclick="sendSched('morning')">Set</button>
    </div>
    <div class="current" id="morning-current">Currently: --</div>
  </div>
  <div class="sched">
    <div class="name">Night</div>
    <div class="desc">Closes at the set time</div>
    <div class="row">
      <input type="time" id="night-time">
      <label class="toggle"><input type="checkbox" id="night-on">On</label>
      <button onclick="sendSched('night')">Set</button>
    </div>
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
function posForWidth(w) {
  const pos = 100 * (1 - (w - GATHERED_PCT) / (HALF_PCT - GATHERED_PCT));
  return Math.round(Math.min(100, Math.max(0, pos)));
}

// ---- Rendering --------------------------------------------------------------
const STATE_TEXT = { STOPPED: 'Stopped', MOVING_OPEN: 'Opening…', MOVING_CLOSED: 'Closing…',
                     OPEN: 'Open', CLOSED: 'Closed', FAULT: 'Fault' };
const FAULT_TEXT = {
  RUNAWAY: 'Motor ran too long without reaching the end. Check it is still on the pulley.',
  OVERTRAVEL: 'Motor turned far past the end of travel. Check it is still on the pulley.'
};

function shownPos(m) {
  if (!m) return 50;
  if (m.pos >= 0) return m.pos;
  if (m.state === 'OPEN') return 100;
  if (m.state === 'CLOSED' || m.state === 'FAULT') return 0;
  return 50;
}

function displayTarget(side, m) {
  const u = ui[side];
  if (u.dragging) return u.val;
  if (m && m.target >= 0) return m.target;
  if (u.val !== null && performance.now() - u.pendingT < 1500) return u.val;  // command in flight
  return null;
}

function render() {
  let canDrag = false;
  for (const side of SIDES) {
    const m = status ? status[side] : null;
    const panel = $(side + '-panel'), ghost = $(side + '-ghost');
    const cal = !!m && m.pos >= 0, fault = !!m && m.state === 'FAULT';
    if (cal && !fault) canDrag = true;

    const pos = shownPos(m);
    panel.style.width = widthFor(pos) + '%';
    panel.classList.toggle('uncal', !!m && !cal && !fault);
    panel.classList.toggle('fault', fault);
    panel.classList.toggle('grabbed', ui[side].dragging);

    const t = (cal && !fault) ? displayTarget(side, m) : null;
    if (t !== null && Math.abs(t - pos) >= 1) {
      ghost.style.width = widthFor(t) + '%';
      ghost.firstChild.textContent = t + '%';
      ghost.style.display = 'block';
    } else {
      ghost.style.display = 'none';
    }

    if (!m) continue;
    const st = $(side + '-state');
    st.textContent = STATE_TEXT[m.state] || m.state;
    st.className = 'state' + (m.state.startsWith('MOVING') ? ' moving' : '') +
                   (m.state === 'OPEN' ? ' open' : '') + (fault ? ' fault' : '');
    $(side + '-pct').textContent = cal ? m.pos + '%' : '';

    $(side + '-btns').classList.toggle('hidden', fault);
    $(side + '-alert').classList.toggle('hidden', !fault);
    if (fault) $(side + '-alert-text').textContent = FAULT_TEXT[m.fault] || 'Motor fault.';

    let hint = '';
    if (!fault && !cal) hint = 'Position unknown: run a full Close, then a full Open to enable dragging.';
    else if (m.obst) hint = 'Stopped early (obstruction?). If it is actually at the end, press the same button again.';
    $(side + '-hint').textContent = hint;
  }
  $('drag-hint').classList.toggle('hidden', !canDrag || SIDES.some(s => ui[s].dragging));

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
// Press anywhere on a curtain's half of the window and slide: the curtain's
// edge moves by however far your finger moves (relative, so it never jumps).
// Go-to commands stream while dragging (throttled, one in flight, only on
// change); the firmware retargets in place, so the real curtain follows.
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

const win = $('window');
let drag = null;  // { side, startX, startWidth, pointerId }

win.addEventListener('pointerdown', e => {
  if (!status || drag) return;
  const r = win.getBoundingClientRect();
  const side = (e.clientX - r.left < r.width / 2) ? 'left' : 'right';
  const m = status[side];
  if (m.pos < 0 || m.state === 'FAULT') return;  // uncalibrated / faulted: no dragging
  const t = displayTarget(side, m);
  drag = { side, startX: e.clientX, startWidth: widthFor(t !== null ? t : m.pos), pointerId: e.pointerId };
  win.setPointerCapture(e.pointerId);
  const u = ui[side];
  u.dragging = true;
  u.sentVal = null;
  u.val = posForWidth(drag.startWidth);
  if (navigator.vibrate) navigator.vibrate(10);
  render();
  wake();
});
win.addEventListener('pointermove', e => {
  if (!drag || e.pointerId !== drag.pointerId) return;
  const r = win.getBoundingClientRect();
  const dx = (e.clientX - drag.startX) / r.width * 100;  // % of window width
  const w = drag.side === 'left' ? drag.startWidth + dx : drag.startWidth - dx;
  const u = ui[drag.side];
  const v = posForWidth(w);
  if (v === u.val) return;
  u.val = v;
  lastInput = performance.now();
  render();
  pump(drag.side);
});
function endDrag(e) {
  if (!drag || e.pointerId !== drag.pointerId) return;
  const u = ui[drag.side];
  u.dragging = false;
  if (u.val <= 2) u.val = 0;        // snap: drive into the limit (re-anchors)
  else if (u.val >= 98) u.val = 100;
  pump(drag.side);
  drag = null;
  render();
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
