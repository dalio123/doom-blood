// Connects the page to doom.wasm: keyboard, mouse, screen, speakers and saved games.
// The game itself is the Blood code in ../src; its side of these calls is src/web.blood.
'use strict';

const QUIT = 1, MOUSE = 2, MENU = 4, PLAYING = 8;
const RATE = 44100, CHUNK = 1024, TICRATE = 35;
const $ = (id) => document.getElementById(id);
const canvas = $('screen'), cover = $('cover'), play = $('play'), note = $('note'), hint = $('hint');
const ctx2d = canvas.getContext('2d');
const image = ctx2d.createImageData(320, 200);

let wasm, game = 0n, screenAt, soundAt, state = 0, running = false;

// Memory shared with the game. Views go stale when it grows, so make them fresh.
const bytes = (at, n) => new Uint8Array(wasm.memory.buffer, at, n);
function alloc(n) {
  const at = wasm.blood_alloc(n, 16) >>> 0;
  if (!at) throw new Error('out of memory');
  return at;
}
function lend(data, use) {
  const n = Math.max(data.length, 1), at = alloc(n);
  bytes(at, data.length).set(data);
  try { return use(at, data.length); } finally { wasm.blood_free(at, n); }
}
/** Read bytes from a function that copies into a buffer and returns the size it needs. */
function collect(get) {
  const need = get(0, 0) >>> 0;
  if (!need) return new Uint8Array(0);
  const at = alloc(need);
  get(at, need);
  const out = bytes(at, need).slice();
  wasm.blood_free(at, need);
  return out;
}

// Saved games and settings.

const db = new Promise((resolve) => {
  try {
    const open = indexedDB.open('blood-doom', 1);
    open.onupgradeneeded = () => open.result.createObjectStore('saves');
    open.onsuccess = () => resolve(open.result);
    open.onerror = () => resolve(null);
  } catch { resolve(null); }
});
async function readSave(slot) {
  const d = await db;
  if (!d) return null;
  return new Promise((resolve) => {
    const r = d.transaction('saves').objectStore('saves').get(slot);
    r.onsuccess = () => resolve(r.result ?? null);
    r.onerror = () => resolve(null);
  });
}
async function writeSave(slot, data) {
  const d = await db;
  const failed = () => say('This browser could not keep the saved game. It will be lost when you close the page.');
  if (!d) return failed();
  const t = d.transaction('saves', 'readwrite');
  t.objectStore('saves').put(data, slot);
  t.onerror = t.onabort = failed;
}
let keptSettings = '';
function readSettings() { try { return localStorage.getItem('blood-doom') ?? ''; } catch { return ''; } }
function keepSettings() {
  if (!game) return;
  const text = new TextDecoder().decode(collect((at, n) => wasm.doom_get_settings(game, at, n)));
  if (text === keptSettings) return;
  keptSettings = text;
  try { localStorage.setItem('blood-doom', text); } catch { /* storage is off */ }
}
function keepSaves() {
  const changed = wasm.doom_changed_saves(game);
  for (let i = 0; i < 6; i++) if (changed & (1 << i)) writeSave(i, collect((at, n) => wasm.doom_get_save(game, i, at, n)));
}

let hintTimer = 0;
function say(text) {
  hint.textContent = text;
  hint.hidden = false;
  clearTimeout(hintTimer);
  hintTimer = setTimeout(() => { hintTimer = 0; }, 6000);
}

// Sound. A plain http:// page gets no AudioWorklet, so queue short buffers a little ahead.

let audio = null, soundEnd = 0;
function startSound() {
  if (!audio) {
    try { audio = new AudioContext({ sampleRate: RATE, latencyHint: 'interactive' }); } catch { return; }
  }
  audio.resume();
}
function feedSound() {
  if (!audio || audio.state !== 'running') return;
  const now = audio.currentTime;
  if (soundEnd < now + 0.005) soundEnd = now + 0.02;
  while (soundEnd < now + 0.09) {
    wasm.doom_sound(game, soundAt, CHUNK * 4, CHUNK);
    const pcm = new Int16Array(wasm.memory.buffer, soundAt, CHUNK * 2);
    const buffer = audio.createBuffer(2, CHUNK, RATE);
    for (let c = 0; c < 2; c++) {
      const out = buffer.getChannelData(c);
      for (let i = 0; i < CHUNK; i++) out[i] = pcm[i * 2 + c] / 32768;
    }
    const source = audio.createBufferSource();
    source.buffer = buffer;
    source.connect(audio.destination);
    source.start(soundEnd);
    soundEnd += CHUNK / RATE;
  }
}

// Keyboard. Codes on the right are the original's.

const KEYS = {
  ArrowRight: 0xae, ArrowLeft: 0xac, ArrowUp: 0xad, ArrowDown: 0xaf,
  Escape: 27, Enter: 13, NumpadEnter: 13, Tab: 9, Backspace: 127, Pause: 255, Space: 32,
  ShiftLeft: 182, ShiftRight: 182, ControlLeft: 157, ControlRight: 157, AltLeft: 184, AltRight: 184,
  F1: 187, F2: 188, F3: 189, F4: 190, F5: 191, F6: 192, F7: 193, F8: 194, F9: 195, F10: 196, F11: 215,
  Minus: 45, NumpadSubtract: 45, Equal: 61, NumpadAdd: 61, Comma: 44, Period: 46, Slash: 47, Semicolon: 59, Quote: 39,
};
function keyFor(e) {
  if (KEYS[e.code]) return KEYS[e.code];
  const digit = /^(?:Digit|Numpad)(\d)$/.exec(e.code);
  if (digit) return 48 + Number(digit[1]);
  // Letters follow the keyboard layout, or the key's position when the layout isn't Latin.
  if (/^[a-z]$/i.test(e.key)) return e.key.toLowerCase().charCodeAt(0);
  const letter = /^Key([A-Z])$/.exec(e.code);
  return letter ? letter[1].charCodeAt(0) + 32 : 0;
}
const REPEATS = new Set([KEYS.ArrowUp, KEYS.ArrowDown, KEYS.ArrowLeft, KEYS.ArrowRight, KEYS.Backspace]);
const held = new Map();
let lastEsc = 0;

function tap(key) { wasm.doom_key(game, key, 1); wasm.doom_key(game, key, 0); }
/** Browsers take Esc to free the mouse, and some also report the key. Count it once. */
function escOnce() {
  const now = performance.now();
  if (now - lastEsc < 250) return false;
  lastEsc = now;
  return true;
}
addEventListener('keydown', (e) => {
  if (!running || e.metaKey) return;
  if (e.altKey && e.code === 'Enter') {
    e.preventDefault();
    if (!e.repeat) toggleFullscreen();
    return;
  }
  const key = keyFor(e);
  if (!key) return;
  e.preventDefault();
  if (e.repeat && !((state & MENU) && REPEATS.has(key))) return;
  if (key === KEYS.Escape && !e.repeat && !escOnce()) return;
  held.set(e.code, key);
  wasm.doom_key(game, key, 1);
});
addEventListener('keyup', (e) => {
  const key = held.get(e.code);
  if (!running || key === undefined) return;
  e.preventDefault();
  held.delete(e.code);
  wasm.doom_key(game, key, 0);
});
function releaseAll() {
  held.clear();
  buttons = 0;
  if (running) wasm.doom_release(game);
}
addEventListener('blur', releaseAll);

// Mouse.

let dx = 0, wheel = 0, buttons = 0, wantLock = false;
const locked = () => document.pointerLockElement === canvas;
function lockMouse() {
  try { Promise.resolve(canvas.requestPointerLock()).catch(() => {}); } catch { /* the hint stays up */ }
}
canvas.addEventListener('mousedown', (e) => {
  if (!running) return;
  e.preventDefault();
  canvas.focus();
  if (audio && audio.state !== 'running') audio.resume();
  if ((state & MOUSE) && !locked()) { wantLock = true; lockMouse(); return; }
  if (e.button === 0) buttons |= 1;
  if (e.button === 2) buttons |= 2;
});
addEventListener('mouseup', (e) => {
  if (e.button === 0) buttons &= ~1;
  if (e.button === 2) buttons &= ~2;
});
addEventListener('mousemove', (e) => { if (locked()) dx += e.movementX; });
canvas.addEventListener('wheel', (e) => { e.preventDefault(); if (e.deltaY) wheel = e.deltaY < 0 ? 1 : -1; }, { passive: false });
canvas.addEventListener('contextmenu', (e) => e.preventDefault());
document.addEventListener('pointerlockchange', () => {
  if (locked() || !running) return;
  buttons = 0;
  // The player pressed Esc to get the mouse back, which in Doom opens the menu.
  if ((state & MOUSE) && document.hasFocus() && escOnce()) tap(KEYS.Escape);
});

function toggleFullscreen() {
  if (document.fullscreenElement) document.exitFullscreen();
  else document.documentElement.requestFullscreen().catch(() => {});
}
// Ctrl+W closes a tab, and Ctrl is also a fire key.
addEventListener('beforeunload', (e) => { if (running && (state & PLAYING)) e.preventDefault(); });
document.addEventListener('visibilitychange', () => { if (document.hidden && running) { releaseAll(); keepSettings(); } });
addEventListener('pagehide', () => { if (running) keepSettings(); });

// The main loop.

let start = 0, done = 0, lastState = 0;
function draw() {
  wasm.doom_screen(game, screenAt, 256000);
  image.data.set(bytes(screenAt, 256000));
  ctx2d.putImageData(image, 0, 0);
}
function frame(now) {
  if (!running) return;
  try {
    const due = Math.floor((now - start) * TICRATE / 1000) - done;
    if (due > 0) {
      done += due;
      // After a pause, skip the lost time instead of racing through it.
      state = wasm.doom_tics(game, due > 4 ? 1 : due, Math.round(dx), buttons, wheel);
      dx = wheel = 0;
      keepSaves();
      if (state & QUIT) return stop('Play again', '');
      draw();
      if (!(state & MOUSE) && locked()) document.exitPointerLock();
      // Take the mouse back after a menu. Browsers may refuse, and then the hint asks for a click.
      if ((state & MOUSE) && !(lastState & MOUSE) && wantLock && !locked()) lockMouse();
      if ((lastState & MENU) && !(state & MENU)) keepSettings();
      lastState = state;
      if (!hintTimer) {
        hint.hidden = !(state & MOUSE) || locked();
        if (!hint.hidden) hint.textContent = 'Click to aim with the mouse';
      }
    }
    feedSound();
  } catch (err) {
    console.error(err);
    // The game's memory can't be trusted now, so a new page has to start over.
    game = 0n;
    return stop('Reload', 'The game stopped because of an error. Your saved games are safe.', true);
  }
  requestAnimationFrame(frame);
}
function stop(label, text, reload = false) {
  if (!reload) keepSettings();
  running = false;
  state = 0;
  hint.hidden = true;
  if (locked()) document.exitPointerLock();
  if (audio) audio.suspend();
  play.textContent = label;
  note.textContent = text;
  play.onclick = () => (reload ? location.reload() : begin().catch(fail));
  cover.hidden = false;
  play.focus();
}

let module, wad;
async function begin() {
  wasm = (await WebAssembly.instantiate(module, {})).exports;
  wasm.__wasm_call_ctors?.();
  const settings = new TextEncoder().encode(readSettings());
  game = lend(wad, (w, wn) => lend(settings, (s, sn) => wasm.doom_start(w, wn, s, sn)));
  if (!game) throw new Error("The server's file isn't a Doom WAD.");
  screenAt = alloc(256000);
  soundAt = alloc(CHUNK * 4);
  for (let i = 0; i < 6; i++) {
    const data = await readSave(i);
    if (data) lend(data, (at, n) => wasm.doom_put_save(game, i, at, n));
  }
  if (play.disabled) {
    // Show the title picture behind the start panel.
    for (const n of [1, 99, 1]) wasm.doom_tics(game, n, 0, 0, 0);
    draw();
    play.disabled = false;
    play.textContent = 'Play';
    note.textContent = '';
    play.onclick = go;
    play.focus();
  } else go();
}
function go() {
  cover.hidden = true;
  running = true;
  held.clear();
  buttons = dx = wheel = 0;
  startSound();
  canvas.focus();
  start = performance.now();
  done = 0;
  requestAnimationFrame(frame);
}
function fail(err) {
  console.error(err);
  play.disabled = false;
  play.textContent = 'Try again';
  play.onclick = () => location.reload();
  note.textContent = err.message;
}

async function download(url, progress) {
  const r = await fetch(url);
  if (!r.ok) throw new Error(url === 'doom.wad' ? "The server can't read its Doom WAD." : `The server has no ${url}.`);
  const total = Number(r.headers.get('content-length')) || 0;
  const parts = [];
  let size = 0;
  for (const reader = r.body.getReader(); ;) {
    const { done: end, value } = await reader.read();
    if (end) break;
    parts.push(value);
    size += value.length;
    if (total) progress(size / total);
  }
  const out = new Uint8Array(size);
  let at = 0;
  for (const p of parts) { out.set(p, at); at += p.length; }
  return out;
}
(async () => {
  const code = download('doom.wasm', () => {});
  const data = download('doom.wad', (f) => { play.textContent = `Loading ${Math.round(f * 100)}%`; });
  [module, wad] = await Promise.all([code.then((b) => WebAssembly.compile(b)), data]);
  await begin();
})().catch(fail);
