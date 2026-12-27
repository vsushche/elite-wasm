// node test/smoke.js путь/к/ELITE.EXE : запускает игру без экрана и жмёт случайные клавиши
const fs = require('fs'), path = require('path');
if (!process.argv[2]) { console.error('Укажите путь к ELITE.EXE'); process.exit(2); }
const js = fs.readFileSync(path.join(__dirname, '../docs/core.js'), 'utf8');
const wasm = Buffer.from(js.match(/PC_WASM="([^"]+)"/)[1], 'base64');
const E = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
const exe = fs.readFileSync(process.argv[2]);
new Uint8Array(E.memory.buffer).set(exe, E.loadBuf());
E.setClock(43200);
if (!E.boot(exe.length)) { console.error('Это не EXE'); process.exit(1); }
E.speed(700);
const run = ms => { for (let t = 0; t < ms; t += 10) { E.run(10000); E.audioClear(); } };
const key = (c, hold = 120) => { E.key(c); run(hold); E.key(c | 128); run(60); };
run(5000); key(57); run(2000); key(57); run(2000);
let seed = 5; const rnd = n => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) % n;
const keys = [16, 30, 24, 25, 57, 51, 52, 20, 50, 22, 23, 35, 36, 46, 48, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 72, 75, 77, 80];
for (let i = 0; i < 1000; i++) {
  key(keys[rnd(keys.length)], 50 + rnd(900));
  if (E.state() || E.bad() || E.unknown()) { console.error('Сбой на шаге', i, 'state', E.state(), 'op', E.unknown().toString(16)); process.exit(1); }
}
console.log('OK, игрового времени, с:', Math.floor(E.frameNo() / 60));
