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
    </div>
    <div class="current" id="morning-current">--</div>
  </div>
  <div class="sched">
    <div class="name">Night</div>
    <div class="desc">Closes at the set time</div>
    <div class="row">
      <input type="time" id="night-time">
      <label class="toggle"><input type="checkbox" id="night-on">On</label>
    </div>
    <div class="current" id="night-current">--</div>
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
// ---- Polling ----------------------------------------------------------------
// The ESP32 serves one request at a time over a fresh connection each, so
// polling is kept modest: faster while a curtain is moving or a command is
// waiting to be confirmed, slower otherwise, paused while the tab is hidden.
// Queued commands always go before the next poll.
const POLL_ACTIVE_MS = 250;
const POLL_IDLE_MS   = 1500;
const FETCH_TIMEOUT_MS = 2500;
const PENDING_GIVEUP_MS = 4000;  // drop a ghost if the device never starts moving

// Curtain geometry, in % of the window width: a fully open panel bunches to
// GATHERED_PCT; a closed one covers its half.
const GATHERED_PCT = 10, HALF_PCT = 50;

const SIDES = ['left', 'right'];
const $ = id => document.getElementById(id);
let status = null, timer = null, inflight = false, failures = 0;

// Per side: the drag in progress, and the pending (sent, not yet confirmed)
// target, which the ghost curtain shows until a status read confirms it.
const ui = {};
for (const s of SIDES) ui[s] = { dragging: false, val: null, pending: null };

// ---- Geometry ---------------------------------------------------------------
function widthFor(pos) { return GATHERED_PCT + (HALF_PCT - GATHERED_PCT) * (1 - pos / 100); }
function posForWidth(w) {
  const pos = 100 * (1 - (w - GATHERED_PCT) / (HALF_PCT - GATHERED_PCT));
  return Math.round(Math.min(100, Math.max(0, pos)));
}

// ---- Pending targets --------------------------------------------------------
function setPending(side, val) {
  ui[side].pending = { val, sentAt: performance.now(), seenMoving: false };
}
// Called with every fresh status: keep the ghost until the device has moved
// there (or clearly isn't going to).
function updatePending(side, m) {
  const p = ui[side].pending;
  if (!p || queuedMove(side)) return;  // not delivered yet
  const moving = m.state.startsWith('MOVING');
  if (moving) { p.seenMoving = true; return; }
  const arrived = m.pos >= 0 && Math.abs(m.pos - p.val) <= 2;
  const ended = p.seenMoving;
  const gaveUp = performance.now() - p.sentAt > PENDING_GIVEUP_MS;
  if (arrived || ended || gaveUp || m.state === 'FAULT') ui[side].pending = null;
}
function ghostTarget(side) {
  const u = ui[side];
  if (u.dragging) return u.val;
  return u.pending ? u.pending.val : null;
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

    const t = (cal && !fault) ? ghostTarget(side) : null;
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
    const note = ui[side].note;
    if (queuedMove(side)) hint = 'Sending…';
    else if (note && performance.now() < note.until) hint = note.text;
    else if (!fault && !cal) hint = 'Position unknown: run a full Close, then a full Open to enable dragging.';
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

// ---- Schedules (saved automatically on change) ----------------------------
// Inputs load once from the device and are never overwritten by polls (a
// native time picker mid-edit doesn't reliably count as focused). Changes are
// sent shortly after the last edit; "Saved" shows once the device agrees.
const scheduleLoaded = { morning: false, night: false };
const schedTimers = {};
function pad(n) { return String(n).padStart(2, '0'); }
function schedText(s) { return pad(s.h) + ':' + pad(s.m) + (s.on ? ' · On' : ' · Off'); }
function updateSchedule(which, s) {
  if (!scheduleLoaded[which]) {
    $(which + '-time').value = pad(s.h) + ':' + pad(s.m);
    $(which + '-on').checked = s.on;
    scheduleLoaded[which] = true;
  }
  if (schedTimers[which]) return;  // edit not sent yet
  const v = $(which + '-time').value, on = $(which + '-on').checked;
  const saved = v === pad(s.h) + ':' + pad(s.m) && on === s.on;
  $(which + '-current').textContent = saved ? 'Saved · ' + schedText(s) : 'Saving…';
}
function schedChanged(which) {
  clearTimeout(schedTimers[which]);
  $(which + '-current').textContent = 'Saving…';
  schedTimers[which] = setTimeout(() => {
    schedTimers[which] = null;
    const v = $(which + '-time').value;
    if (!v) return;
    const [h, m] = v.split(':').map(Number);
    enqueue({ cmd: 'set_' + which, hour: h, min: m, enabled: $(which + '-on').checked });
  }, 600);
}
for (const w of ['morning', 'night']) {
  $(w + '-time').addEventListener('change', () => schedChanged(w));
  $(w + '-on').addEventListener('change', () => schedChanged(w));
}

// ---- Polling ----------------------------------------------------------------
function busy() {
  return SIDES.some(s => ui[s].pending || ui[s].dragging ||
                         (status && status[s].state.startsWith('MOVING')));
}

async function poll() {
  const ctl = new AbortController();
  const to = setTimeout(() => ctl.abort(), FETCH_TIMEOUT_MS);
  try {
    const r = await fetch('/status', { cache: 'no-store', signal: ctl.signal });
    status = await r.json();
    failures = 0;
    for (const s of SIDES) updatePending(s, status[s]);
    render();
  } catch (e) {
    failures++;
  }
  clearTimeout(to);
  // One missed poll is normal on WiFi; only call it offline after a few.
  $('dot').className = 'dot ' + (failures === 0 ? 'on' : failures < 3 ? '' : 'off');
  $('live').textContent = failures < 3 ? 'connected' : 'offline';
}

async function tick() {
  timer = null;
  if (document.hidden || queue.length) return;  // commands first; the queue wakes us
  inflight = true;
  await poll();
  inflight = false;
  schedule();
}
function schedule() {
  if (timer || inflight || document.hidden) return;
  timer = setTimeout(tick, busy() ? POLL_ACTIVE_MS : POLL_IDLE_MS);
}
function wake() {  // poll as soon as the current request (if any) finishes
  if (timer) { clearTimeout(timer); timer = null; }
  if (!inflight) tick();
}
document.addEventListener('visibilitychange', () => { if (!document.hidden) wake(); });

// ---- Command queue ----------------------------------------------------------
// Every press goes into a queue that is sent one request at a time and retried
// until the device answers, so a press made while the connection is slow is
// not lost. Only the latest intent per curtain is kept (Open, then drag, then
// Close before anything was sent = just Close); Stop jumps the queue and
// cancels that curtain's waiting moves; anything undelivered after
// CMD_EXPIRE_MS is dropped so a curtain never moves long after the tap.
// Retrying is safe: every command gives the same result when repeated.
const CMD_EXPIRE_MS = 8000;
const CMD_TIMEOUT_MS = 2500;
const CMD_RETRY_MS = 250;
let queue = [], sending = false;

function sideOf(c) { return SIDES.find(s => c.endsWith('_' + s)) || null; }
function isMove(c) { return /^(open|close|stop|goto)_/.test(c); }
function queuedMove(side) { return queue.some(q => q.side === side && isMove(q.body.cmd)); }
function note(side, text) { if (side) ui[side].note = { text, until: performance.now() + 4000 }; }

function enqueue(body) {
  const side = sideOf(body.cmd);
  const item = { body, side, at: performance.now() };
  if (isMove(body.cmd) && side) {
    queue = queue.filter(q => q.sending || !(q.side === side && isMove(q.body.cmd)));
  } else {
    queue = queue.filter(q => q.sending || q.body.cmd !== body.cmd);  // e.g. latest schedule edit wins
  }
  if (body.cmd.startsWith('stop_')) queue.splice(queue[0] && queue[0].sending ? 1 : 0, 0, item);
  else queue.push(item);
  render();
  pumpQueue();
}

// 'ok' | 'rejected' (device said no; don't retry) | 'failed' (retry)
async function post(body) {
  const ctl = new AbortController();
  const to = setTimeout(() => ctl.abort(), CMD_TIMEOUT_MS);
  try {
    const r = await fetch('/command', { method: 'POST', headers: { 'Content-Type': 'application/json' },
                                        body: JSON.stringify(body), signal: ctl.signal });
    return r.ok ? 'ok' : (r.status === 400 ? 'rejected' : 'failed');
  } catch (e) {
    return 'failed';
  } finally {
    clearTimeout(to);
  }
}

async function pumpQueue() {
  if (sending) return;
  sending = true;
  while (queue.length) {
    const item = queue[0];
    if (performance.now() - item.at > CMD_EXPIRE_MS) {
      queue.shift();
      if (item.side && isMove(item.body.cmd)) { ui[item.side].pending = null; note(item.side, 'Not sent: no connection.'); }
      render();
      continue;
    }
    item.sending = true;
    const res = await post(item.body);
    item.sending = false;
    if (res === 'failed') { await new Promise(r => setTimeout(r, CMD_RETRY_MS)); continue; }
    const i = queue.indexOf(item);
    if (i >= 0) queue.splice(i, 1);
    if (item.side && ui[item.side].pending) {
      if (res === 'ok') ui[item.side].pending.sentAt = performance.now();  // start the give-up clock now
      else if (isMove(item.body.cmd)) ui[item.side].pending = null;
    }
    if (res === 'rejected') note(item.side, 'The device refused that command.');
    render();
  }
  sending = false;
  wake();
}

function cmd(c) {
  const side = sideOf(c);
  const m = status && status[side];
  if (c.startsWith('open_')) setPending(side, 100);
  else if (c.startsWith('close_')) setPending(side, 0);
  else ui[side].pending = null;  // stop
  if (!m || m.pos < 0) ui[side].pending = null;  // no position to ghost
  enqueue({ cmd: c });
}
function fixedIt(side) { enqueue({ cmd: 'clear_fault_' + side }); }
function recalibrate() {
  if (confirm("Forget both curtains' calibration?")) enqueue({ cmd: 'recalibrate' });
}

// ---- Dragging ---------------------------------------------------------------
// Press anywhere on a curtain's half of the window and slide: the ghost
// curtain follows your finger (relative, so it never jumps). On release one
// go-to command is queued; the ghost stays until the device confirms.
const win = $('window');
let drag = null;  // { side, startX, startWidth, pointerId }

win.addEventListener('pointerdown', e => {
  if (!status || drag) return;
  const r = win.getBoundingClientRect();
  const side = (e.clientX - r.left < r.width / 2) ? 'left' : 'right';
  const m = status[side];
  if (m.pos < 0 || m.state === 'FAULT') return;  // uncalibrated / faulted: no dragging
  const t = ghostTarget(side);
  drag = { side, startX: e.clientX, startWidth: widthFor(t !== null ? t : m.pos), pointerId: e.pointerId };
  win.setPointerCapture(e.pointerId);
  const u = ui[side];
  u.dragging = true;
  u.val = posForWidth(drag.startWidth);
  if (navigator.vibrate) navigator.vibrate(10);
  render();
});
win.addEventListener('pointermove', e => {
  if (!drag || e.pointerId !== drag.pointerId) return;
  const r = win.getBoundingClientRect();
  const dx = (e.clientX - drag.startX) / r.width * 100;  // % of window width
  const w = drag.side === 'left' ? drag.startWidth + dx : drag.startWidth - dx;
  const v = posForWidth(w);
  if (v === ui[drag.side].val) return;
  ui[drag.side].val = v;
  render();
});
function endDrag(e) {
  if (!drag || e.pointerId !== drag.pointerId) return;
  const side = drag.side, u = ui[side];
  drag = null;
  u.dragging = false;
  let v = u.val;
  if (v <= 2) v = 0;        // snap: drive into the limit (re-anchors)
  else if (v >= 98) v = 100;
  const m = status[side];
  if (Math.abs(v - m.pos) < 1 && !m.state.startsWith('MOVING')) { render(); return; }  // a tap
  setPending(side, v);
  enqueue({ cmd: 'goto_' + side, pos: v });
}
win.addEventListener('pointerup', endDrag);
win.addEventListener('pointercancel', endDrag);

render();
tick();
</script>
</body>
</html>
)rawliteral";
