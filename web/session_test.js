// node session_test.js doom.wasm WAD OUT TICS : must write the same file as `doom --web WAD OUT TICS`.
'use strict';
const fs = require('fs');
const [, , code, wadPath, out, ticsText] = process.argv;
const w = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(code)), {}).exports;
w.__wasm_call_ctors?.();
const mem = (at, n) => new Uint8Array(w.memory.buffer, at, n);
const hash = (at, n) => {
  let h = 2166136261;
  for (const b of mem(at, n)) h = Math.imul(h ^ b, 16777619);
  return (h >>> 0).toString(16).padStart(8, '0');
};
const wad = fs.readFileSync(wadPath);
const p = w.blood_alloc(wad.length, 16) >>> 0;
mem(p, wad.length).set(wad);
const h = w.doom_start(p, wad.length, 0, 0);
w.blood_free(p, wad.length);
const screen = w.blood_alloc(256000, 16) >>> 0, pcm = w.blood_alloc(5040, 16) >>> 0;
const c = (s) => s.charCodeAt(0), F1 = 187, CTRL = 157, LEFT = 0xac, RIGHT = 0xae;
const keys = [27, 13, 13, 13, 0, 0, c('w'), c('w'), LEFT, CTRL, c('e'), c('d'), c('w'), 9, c('s'), RIGHT];
const extra = { 2000: F1 + 1, 2010: 13, 2020: c('a'), 2030: 13, 2300: F1 + 2, 2310: 13 };
const lines = [], began = performance.now();
let worst = 0;
for (let t = 0; t < Number(ticsText); t++) {
  const k = t < 900 ? 0 : t < 980 ? keys[Math.floor((t - 900) / 20)] : keys[4 + Math.floor(t / 9) % 12];
  const part = t < 980 ? (t - 900) % 20 : t % 9;
  if (t >= 900 && k) {
    if (part === 0) w.doom_key(h, k, 1);
    if (part === 6) w.doom_key(h, k, 0);
  }
  if (extra[t]) { w.doom_key(h, extra[t], 1); w.doom_key(h, extra[t], 0); }
  const a = performance.now();
  const state = w.doom_tics(h, 1, t > 980 ? t % 23 - 11 : 0, 0, 0);
  w.doom_screen(h, screen, 256000);
  w.doom_sound(h, pcm, 5040, 1260);
  if (t > 10) worst = Math.max(worst, performance.now() - a);
  lines.push(`${t} ${state} ${hash(screen, 256000)} ${hash(pcm, 5040)}`);
}
const n = w.doom_get_save(h, 0, 0, 0) >>> 0, s = w.blood_alloc(Math.max(n, 1), 16) >>> 0;
w.doom_get_save(h, 0, s, n);
lines.push(`save ${n} ${hash(s, n)}`);
fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${ticsText} tics, slowest ${worst.toFixed(1)} ms, all in ${((performance.now() - began) / 1000).toFixed(1)} s, memory ${(w.memory.buffer.byteLength / 1048576).toFixed(0)} MB`);
