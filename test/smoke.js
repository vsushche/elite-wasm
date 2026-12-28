// node test/smoke.js                        : проверяет elite.html
// node test/smoke.js index.html elite.bin   : проверяет сайт, игра берётся из файла
// Запускает игру без экрана и жмёт случайные клавиши
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(path.join(__dirname, '..', process.argv[2] || 'elite.html'), 'utf8');
const wasm = Buffer.from(html.match(/PC_WASM="([^"]+)"/)[1], 'base64');
const E = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
E.boot();
if (process.argv[3]) new Uint8Array(E.memory.buffer).set(fs.readFileSync(process.argv[3]), E.gameAt());
E.speed(700);
let time = 0;
const run = ms => { time += ms; for (let t = 0; t < ms; t += 10) { E.run(10000); E.audioClear(); } };
const key = (c, hold = 120) => { E.key(c); run(hold); E.key(c | 128); run(60); };
run(5000); key(57); run(2000); key(57); run(2000);
// каталог: сохраняем ABC и смотрим, что под меню диска появилось имя
key(68); run(800); key(1); run(800);
key(31); run(500); [30, 48, 46, 28].forEach(k => key(k)); run(2500); key(57); run(500); key(46); run(2500);
const list = new Uint32Array(E.memory.buffer, E.screen(), 64000).subarray(320 * 100, 320 * 112);
if (!list.includes(0xFFFFFFFF)) { console.error('Каталог пуст'); process.exit(1); }
key(57); run(500);
let seed = 5; const rnd = n => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) % n;
const keys = [16, 30, 24, 25, 57, 51, 52, 20, 50, 22, 23, 35, 36, 46, 48, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 72, 75, 77, 80];
for (let i = 0; i < 1000; i++) {
  key(keys[rnd(keys.length)], 50 + rnd(900));
  if (E.state() || E.unknown()) { console.error('Сбой на шаге', i, 'state', E.state(), 'op', E.unknown().toString(16)); process.exit(1); }
}
console.log('OK, игрового времени, с:', Math.round(time / 1000));
