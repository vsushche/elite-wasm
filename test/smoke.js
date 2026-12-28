// node test/smoke.js : tests index.html
// Runs the game headless and presses random keys
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', 'index.html'), 'utf8');
const wasm = Buffer.from(html.match(/PC_WASM="([^"]+)"/)[1], 'base64');
const E = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
E.boot();
E.speed(700);
// title tune: notes must not break off while the game copies the picture (the level froze for 6 ms every frame)
E.audioRate(48000); E.audioClear();
let same = 0, prev = -1, broken = 0;
for (let t = 0; t < 8000; t += 10) {
  E.run(10000);
  for (const v of new Float32Array(E.memory.buffer, E.audio(), E.audioLen())) {
    if (v === prev) same++; else { if (t > 2000 && same > 150 && prev !== 0.5) broken++; same = 0; prev = v; }
  }
  E.audioClear();
}
if (broken) { console.error('Title tune: broken notes', broken); process.exit(1); }
E.boot(); E.speed(700);
let time = 0;
const run = ms => { time += ms; for (let t = 0; t < ms; t += 10) { E.run(10000); E.audioClear(); } };
const key = (c, hold = 120) => { E.key(c); run(hold); E.key(c | 128); run(60); };
run(5000); key(57); run(2000); key(57); run(2000);
// catalogue: save ABC and check that the name appears below the disc menu
key(68); run(800); key(1); run(800);
key(31); run(500); [30, 48, 46, 28].forEach(k => key(k)); run(2500); key(57); run(500); key(46); run(2500);
const list = new Uint32Array(E.memory.buffer, E.screen(), 64000).subarray(320 * 100, 320 * 112);
if (!list.includes(0xFFFFFFFF)) { console.error('Catalogue is empty'); process.exit(1); }
key(57); run(500);
// tearing: on the slowest CPU the beam overtakes the copying, so a torn screen would add one more picture per frame
E.speed(330); key(59); run(12000); E.key(72); run(600);
let pics = 0, was = '';
for (let t = 0; t < 3000; t += 5) {
  E.run(5000); E.audioClear();
  let now = ''; // the flight window only: the gauges are drawn straight to the screen
  for (let y = 14; y < 136; y++) now += Buffer.from(E.memory.buffer, E.screen() + (y * 320 + 33) * 4, 254 * 4).toString('latin1'); if (now !== was) pics++; was = now;
}
E.key(200); E.speed(700); run(300);
// steering: the pitch must speed up step by step, stop at half of the original limit (23) and die out after the key is released
{
  const mem = Buffer.from(E.memory.buffer), bin = fs.readFileSync(path.join(__dirname, '..', 'elite.bin'));
  const pitch = mem.lastIndexOf(bin.subarray(0x7546, 0x7586)) - 0x7546 + 0x8F40 + 0xA334;
  const seen = [], watch = ms => { for (let t = 0; t < ms; t += 5) { E.run(5000); E.audioClear(); const v = mem.readInt8(pitch); if (v !== seen[seen.length - 1]) seen.push(v); } };
  run(1500); E.key(72); watch(1500); E.key(200); watch(1500);
  if (seen.join() !== '0,1,3,6,10,12,9,6,3,0') { console.error('Pitch rates', seen.join()); process.exit(1); }
}
if (pics > 36) { console.error('Torn screens: pictures in 3 s', pics); process.exit(1); }
// effects: with a triangle wave the beeps the CPU makes must turn into slopes, without a single step
E.tune(4); run(100);
let last = NaN, step = 0, low = 1, high = 0;
E.key(20);
for (let t = 0; t < 2000; t += 10) {
  if (t === 120) E.key(148); if (t === 600) E.key(57); if (t === 1500) E.key(185);
  E.run(10000); for (const v of new Float32Array(E.memory.buffer, E.audio(), E.audioLen())) { step = Math.max(step, Math.abs(v - last) || 0); low = Math.min(low, v); high = Math.max(high, v); last = v; } E.audioClear();
}
E.tune(0);
if (!(step < 0.1 && low < -0.3 && high > 1.3)) { console.error('Effects: step', step, 'range', low, high); process.exit(1); }
// charts: the cross must obey a short press on the fastest CPU too
E.boot(); E.speed(4500); run(5000); key(57); run(2000); key(57); run(2000); key(64); run(2000);
const cross = () => { const p = new Uint32Array(E.memory.buffer, E.screen(), 64000); let n = 0, x = 0; for (let i = 320 * 43; i < 64000; i++) if (p[i] === 0xFF55FF55 && i % 320 > 33 && i % 320 < 300) n++, x += i % 320; return x / n; };
const x0 = cross(); key(77, 300); run(1500);
if (!(cross() - x0 >= 2 && cross() - x0 <= 8)) { console.error('Chart cross moved by', cross() - x0); process.exit(1); }
E.boot(); E.speed(700); run(5000); key(57); run(2000); key(57); run(2000);
let seed = 5; const rnd = n => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) % n;
const keys = [16, 30, 24, 25, 57, 51, 52, 20, 50, 22, 23, 35, 36, 46, 48, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 72, 75, 77, 80];
for (let i = 0; i < 1000; i++) {
  key(keys[rnd(keys.length)], 50 + rnd(900));
  if (E.state() || E.unknown()) { console.error('Failed at step', i, 'state', E.state(), 'op', E.unknown().toString(16)); process.exit(1); }
}
console.log('OK, pictures in 3 s on an XT:', pics, ', game time, s:', Math.round(time / 1000));
