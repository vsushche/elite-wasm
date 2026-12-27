// node tools/unpack.js elite.img [elite.bin] : сохраняет игру как готовый образ памяти
const fs = require('fs'), [, , src, dst = 'elite.bin'] = process.argv;
if (!src) { console.error('Укажите elite.img или ELITE.EXE'); process.exit(2); }
const g = require('../docs/unpack.js')(new Uint8Array(fs.readFileSync(src)));
if (!g) { console.error('Игра не найдена или это другая версия'); process.exit(1); }
fs.writeFileSync(dst, g.bin); console.log(dst, g.bin.length, 'байт');
