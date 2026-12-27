// Готовит игру к запуску: образ диска -> ELITE.EXE -> плоский образ памяти, который эмулятор просто копирует по адресу 0810:0000.
// Работает и на странице, и в Node (tools/unpack.js).
{
const BASE = 0x810, SIZE = 0x18120, ENTRY = [0x8C, 0xD8, 0x50, 0x33, 0xDB, 0x53];   // первые команды игры

// Образ FAT12 или FAT16, с таблицей разделов или без: [[имя, данные], ...]
function readDisk(b) {
  const v = new DataView(b.buffer, b.byteOffset, b.length), tries = [0];
  if (b.length < 512) return [];
  if (v.getUint16(510, true) === 0xAA55) for (let i = 0; i < 4; i++) { const s = v.getUint32(454 + i * 16, true); if (s) tries.push(s * 512); }
  for (const o of tries.reverse()) try {
    const bps = v.getUint16(o + 11, true), spc = b[o + 13], res = v.getUint16(o + 14, true), nf = b[o + 16], re = v.getUint16(o + 17, true);
    const tot = v.getUint16(o + 19, true) || v.getUint32(o + 32, true), spf = v.getUint16(o + 22, true);
    if (bps !== 512 || !spc || !nf || nf > 2 || !re || !spf) continue;
    const fat = o + res * bps, root = fat + nf * spf * bps, data = root + re * 32, cs = spc * bps, n = Math.floor((tot * bps - (data - o)) / cs), f12 = n < 4085;
    const next = c => { if (!f12) return v.getUint16(fat + c * 2, true); const w = v.getUint16(fat + (c * 3 >> 1), true); return c & 1 ? w >> 4 : w & 0xFFF; };
    const read = (c, len) => { const a = []; for (let g = 0; c >= 2 && c < (f12 ? 0xFF8 : 0xFFF8) && g <= n; g++, c = next(c)) a.push(...b.subarray(data + (c - 2) * cs, data + (c - 1) * cs)); return Uint8Array.from(len == null ? a : a.slice(0, len)); };
    const out = [], str = (d, i, l) => String.fromCharCode(...d.subarray(i, i + l)).trim();
    const walk = (d, deep) => { for (let i = 0; i + 32 <= d.length && d[i]; i += 32) {
      const a = d[i + 11], c = d[i + 26] | d[i + 27] << 8; if (d[i] === 0xE5 || a & 8 || d[i] === 46) continue;
      if (a & 16) { if (deep < 4) walk(read(c), deep + 1); } else { const len = new DataView(d.buffer, d.byteOffset + i + 28, 4).getUint32(0, true); if (len <= 262144) out.push([str(d, i, 8) + '.' + str(d, i + 8, 3), read(c, len)]); } } };
    walk(b.subarray(root, data), 0); if (out.length) return out;
  } catch {}
  return [];
}

// ELITE.EXE сжат EXEPACK: распаковываем с конца к началу и прибавляем адрес загрузки к сегментам
function unpackExe(e) {
  const v = new DataView(e.buffer, e.byteOffset, e.length), w = o => v.getUint16(o, true);
  const hdr = w(8) * 16, h = hdr + w(22) * 16;                // заголовок EXEPACK стоит в начале CS
  if (w(0) !== 0x5A4D || h + 16 > e.length || w(h + 14) !== 0x4252) return null;
  if (w(h) || w(h + 2) || w(h + 8) !== 0x3F8 || w(h + 10) !== 0x13EA || w(h + 12) * 16 !== SIZE) return null;   // другая версия игры
  const m = new Uint8Array(SIZE); m.set(e.subarray(hdr, h));
  let s = h - hdr - 1, d = SIZE - 1, c; while (m[s] === 0xFF) s--;
  do {
    c = m[s]; let n = m[s - 1] << 8 | m[s - 2]; s -= 3;
    if ((c & 0xFE) === 0xB0) { const x = m[s--]; while (n--) m[d--] = x; } else if ((c & 0xFE) === 0xB2) while (n--) m[d--] = m[s--]; else return null;
  } while (!(c & 1));
  for (let p = h + 0x112, seg = 0; seg < 0x100000; seg += 0x10000) for (let n = w(p), k = (p += 2, 0); k < n; k++, p += 2) { const a = seg + w(p), x = (m[a] | m[a + 1] << 8) + BASE; m[a] = x; m[a + 1] = x >> 8; }
  return m;
}

// Принимает .img, ELITE.EXE или готовый .bin. Возвращает {bin, saves} или null
const loadGame = b => {
  if (b.length === SIZE && ENTRY.every((x, i) => b[i] === x)) return { bin: b, saves: [] };
  const files = b[0] === 0x4D && b[1] === 0x5A ? [['ELITE.EXE', b]] : readDisk(b);
  for (const [n, d] of files) if (n.endsWith('.EXE')) { let bin = null; try { bin = unpackExe(d); } catch {} if (bin) return { bin, saves: files.filter(f => f[0].endsWith('.CDR')) }; }
  return null;
};
if (typeof module === 'object') module.exports = loadGame; else window.loadGame = loadGame;
}
