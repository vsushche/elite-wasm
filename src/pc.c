// Ровно та часть IBM PC (8086, CGA, PIT, динамик, BIOS, DOS), которой пользуется DOS-игра Elite 1987 года.
// Другим программам этого, скорее всего, не хватит.
// Сборка: ./build.sh
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16;
typedef unsigned int u32; typedef int s32; typedef unsigned long long u64;
#define X __attribute__((visibility("default")))
#include "font.h"

static u8 M[0x100000];
static u16 r[8], s[4], ip;                 // AX CX DX BX SP BP SI DI / ES CS SS DS
enum { AX, CX, DX, BX, SP, BP, SI, DI }; enum { ES, CS, SS, DS };
static u32 cf, zf, sf, iff, df, of;              // PF, AF и TF игра не использует
static int exited;
static u32 lastUnknown;

#define LIN(g, o) ((((u32)(g) << 4) + (u16)(o)) & 0xFFFFF)
static inline u8 rb(u16 g, u16 o) { return M[LIN(g, o)]; }
static inline u16 rw(u16 g, u16 o) { return M[LIN(g, o)] | M[LIN(g, o + 1)] << 8; }
static inline void wb(u16 g, u16 o, u8 v) { u32 a = LIN(g, o); if (a < 0xF0000) M[a] = v; }
static inline void ww(u16 g, u16 o, u16 v) { wb(g, o, v); wb(g, o + 1, v >> 8); }
#define R8(i) (*((u8 *)&r[(i) & 3] + ((i) >> 2)))
#define AL R8(0)
#define AH R8(4)
static inline u8 f8() { return rb(s[CS], ip++); }
static inline u16 f16() { u16 v = rw(s[CS], ip); ip += 2; return v; }
static inline void push(u16 v) { r[SP] -= 2; ww(s[SS], r[SP], v); }
static inline u16 pop() { u16 v = rw(s[SS], r[SP]); r[SP] += 2; return v; }
static u16 getf() { return 0xF002 | cf | zf << 6 | sf << 7 | iff << 9 | df << 10 | of << 11; }
static void setf(u16 f) { cf = f & 1; zf = f >> 6 & 1; sf = f >> 7 & 1; iff = f >> 9 & 1; df = f >> 10 & 1; of = f >> 11 & 1; }
static void intr(u8 n) { push(getf()); iff = 0; push(s[CS]); push(ip); ip = rw(0, n * 4); s[CS] = rw(0, n * 4 + 2); }

// ---------- время: такты PIT, 1 193 182 Гц ----------
static u64 clk, nextLine, nextT0, nextAu, nextEv; static u32 frac, ipt = 14 << 12; // тактов PIT на инструкцию, 16.16
static u32 line;
static u8 irr, isr;
// PIT
static u32 t0rel = 65536; static u8 t0hi; static u16 t0tmp;
static u32 t2rel = 65536; static u8 t2hi; static u16 t2tmp; static u64 t2start;
static u8 p61;
// клавиатура
static u8 kq[64], kh, kt, port60; static u64 kNext;
// CGA: текст 40x25 или графика 320x200
static u8 gfx, r3d9;
static u32 fb[320 * 200];
static const u32 PAL[16] = { 0xFF000000, 0xFFAA0000, 0xFF00AA00, 0xFFAAAA00, 0xFF0000AA, 0xFFAA00AA, 0xFF0055AA, 0xFFAAAAAA,
  0xFF555555, 0xFFFF5555, 0xFF55FF55, 0xFFFFFF55, 0xFF5555FF, 0xFFFF55FF, 0xFF55FFFF, 0xFFFFFFFF };
// звук
#define ABUF 8192
static float ab[ABUF]; static u32 abn; static u32 aRate = 48000, aFrac;
// мышь, джойстик
static s32 mdx, mdy; static u8 mbtn;
static u8 joyOn, joyB; static u32 joyX = 600, joyY = 600; static u64 joyT;

static void drawLine(u32 y) {
  u32 *o = fb + y * 320;
  if (gfx) {
    u8 *v = M + 0xB8000 + (y & 1) * 0x2000 + (y >> 1) * 80; int c = (r3d9 >> 5 & 1) + (r3d9 & 16 ? 8 : 0);
    u32 p[4] = { PAL[r3d9 & 15], PAL[2 + c], PAL[4 + c], PAL[6 + c] };
    for (int i = 0; i < 80; i++) for (int k = 6; k >= 0; k -= 2) *o++ = p[v[i] >> k & 3];
  } else {
    u8 *v = M + 0xB8000 + (y >> 3) * 80;                     // мигание игра отключает: доступны все 16 цветов фона
    for (int i = 0; i < 40; i++, v += 2) for (int k = 7; k >= 0; k--) *o++ = PAL[FONT[v[0] * 8 + (y & 7)] >> k & 1 ? v[1] & 15 : v[1] >> 4];
  }
}
static float spk() {
  if (!(p61 & 2)) return 0; if (!(p61 & 1)) return 1;
  if (t2rel < 60) return .5f;
  float v = 0; for (int i = 0; i < 4; i++) v += ((clk + i * 6 - t2start) % t2rel) < t2rel / 2 ? .25f : 0; return v;
}
static void recalc() { u64 n = nextLine; if (nextT0 < n) n = nextT0; if (nextAu < n) n = nextAu; if (kh != kt && kNext < n) n = kNext; nextEv = n; }
static void events() {
  while (clk >= nextLine) { if (line < 200) drawLine(line); nextLine += 76; if (++line == 262) line = 0; }
  if (clk >= nextT0) { irr |= 1; nextT0 += t0rel; if (nextT0 < clk) nextT0 = clk + t0rel; }
  while (clk >= nextAu) { if (abn < ABUF) ab[abn++] = spk(); aFrac += 1193182; nextAu += aFrac / aRate; aFrac %= aRate; }
  if (kh != kt && clk >= kNext && !(isr & 2) && !(irr & 2)) { port60 = kq[kt]; kt = (kt + 1) & 63; irr |= 2; kNext = clk + 2400; }
  else if (kh != kt && clk >= kNext) kNext = clk + 200;
  recalc();
}

// ---------- порты ----------
static u8 in8(u16 p) {
  switch (p) {
    case 0x40: return 0;                                     // игра узнаёт прежнюю частоту таймера: 0 = 65536
    case 0x60: return port60; case 0x61: return p61;
    case 0x201: { if (!joyOn) return 0xFF; u32 d = (u32)(clk - joyT); return 0xF0 ^ (joyB & 3) << 4 | (d < joyX) | (d < joyY) << 1; }
    case 0x3DA: return line >= 224 && line < 240 ? 8 : 0;
  }
  return 0xFF;
}
static void out8(u16 p, u8 v) {                              // 3D4h, 3D5h, 3D8h только прячут курсор и отключают мигание
  switch (p) {
    case 0x20: isr &= isr - 1; break;
    case 0x43: t0hi = t2hi = 0; break;
    case 0x40: if (!t0hi) t0tmp = v; else { t0rel = t0tmp | v << 8; if (!t0rel) t0rel = 65536; nextT0 = clk + t0rel; recalc(); } t0hi ^= 1; break;
    case 0x42: if (!t2hi) t2tmp = v; else { t2rel = t2tmp | v << 8; if (!t2rel) t2rel = 65536; t2start = clk; } t2hi ^= 1; break;
    case 0x61: p61 = v; break;
    case 0x201: joyT = clk; break;
    case 0x3D9: r3d9 = v; break;
  }
}

// ---------- файлы DOS (в памяти, страница хранит их в браузере) ----------
#define NF 48
#define FMAX 20480
static struct { char name[16]; u32 len; u8 used, data[FMAX]; } F[NF];
static int hf; static u32 hpos, fver; static u16 dtaS, dtaO;   // открыт бывает только один файл static u16 dtaS, dtaO;
static void fname(u16 g, u16 o, char *n) {
  char t[80]; int l = 0; while (l < 79 && (t[l] = rb(g, o + l))) l++; t[l] = 0;
  int b = 0; for (int i = 0; i < l; i++) if (t[i] == '\\' || t[i] == ':' || t[i] == '/') b = i + 1;
  int j = 0; for (; t[b] && j < 12; b++) { char c = t[b]; if (c >= 'a' && c <= 'z') c -= 32; if (c != ' ') n[j++] = c; } n[j] = 0;
}
static int eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int ffind(const char *n) { for (int i = 0; i < NF; i++) if (F[i].used && eq(F[i].name, n)) return i; return -1; }
static void exp83(const char *n, char *o) { int i = 0; for (int k = 0; k < 11; k++) o[k] = ' '; while (*n && *n != '.') { if (*n == '*') { while (i < 8) o[i++] = '?'; n++; } else { if (i < 8) o[i++] = *n; n++; } } if (*n) n++; i = 8; while (*n) { if (*n == '*') { while (i < 11) o[i++] = '?'; n++; } else { if (i < 11) o[i++] = *n; n++; } } }
static char pat[12];
static int fnext(int i) {
  for (; i < NF; i++) if (F[i].used) { char e[12]; exp83(F[i].name, e); int k = 0; while (k < 11 && (pat[k] == '?' || pat[k] == e[k])) k++; if (k == 11) break; }
  if (i >= NF) return 0;
  wb(dtaS, dtaO, i + 1); wb(dtaS, dtaO + 0x15, 0x20);
  for (int k = 0; k < 13; k++) wb(dtaS, dtaO + 0x1E + k, F[i].name[k]);
  return 1;
}
static void carry(int c) { u16 o = r[SP] + 4; u16 f = rw(s[SS], o); ww(s[SS], o, c ? f | 1 : f & ~1); }
static void retZ(int z) { u16 o = r[SP] + 4; u16 f = rw(s[SS], o); ww(s[SS], o, z ? f | 0x40 : f & ~0x40); }

static u8 sec;
static void dos() {
  char n[16]; int i;
  switch (AH) {
    case 0x09: break;                                        // текст виден только после выхода
    case 0x1A: dtaS = s[DS]; dtaO = r[DX]; break;
    case 0x2C: r[DX] = sec << 8; if (++sec == 60) sec = 0; break;   // игра ждёт 7 секунд, пока встанет мотор дисковода: время идёт быстро
    case 0x30: AL = 3; break;
    case 0x3C: fname(s[DS], r[DX], n); i = ffind(n); if (i < 0) for (i = 0; i < NF && F[i].used; i++); if (i >= NF) { r[AX] = 5; carry(1); break; }
      for (int k = 0; k < 16; k++) F[i].name[k] = n[k]; F[i].used = 1; F[i].len = 0; goto op;
    case 0x3D: fname(s[DS], r[DX], n); i = ffind(n); if (i < 0) { r[AX] = 2; carry(1); break; }
    op: hf = i; hpos = 0; r[AX] = 5; carry(0); break;
    case 0x3E: carry(0); break;
    case 0x3F: case 0x40: {
      u32 c = r[CX], k = 0; i = hf;
      if (AH == 0x3F) for (; k < c && hpos < F[i].len; k++) wb(s[DS], r[DX] + k, F[i].data[hpos++]);
      else { for (; k < c && hpos < FMAX; k++) F[i].data[hpos++] = rb(s[DS], r[DX] + k); F[i].len = hpos; fver++; }
      r[AX] = k; carry(0); break; }
    case 0x41: fname(s[DS], r[DX], n); i = ffind(n); if (i < 0) { r[AX] = 2; carry(1); } else { F[i].used = 0; fver++; carry(0); } break;
    case 0x43: fname(s[DS], r[DX], n); i = ffind(n); if (i < 0) { r[AX] = 2; carry(1); } else { if (!AL) r[CX] = 0; carry(0); } break;
    case 0x4E: fname(s[DS], r[DX], n); exp83(n, pat); if (fnext(0)) carry(0); else { r[AX] = 0x12; carry(1); } break;
    case 0x4F: if (fnext(rb(dtaS, dtaO))) carry(0); else { r[AX] = 0x12; carry(1); } break;
    default: lastUnknown = 0x210000 | r[AX]; carry(1);
  }
}
static void mouse() {
  switch (r[AX]) {
    case 0: r[AX] = 0xFFFF; r[BX] = 2; mdx = mdy = 0; break;
    case 5: r[AX] = mbtn; break;
    case 11: r[CX] = mdx; r[DX] = mdy; mdx = mdy = 0; break;
    default: lastUnknown = 0x330000 | r[AX];
  }
}
static void trap(u8 n) {
  switch (n) {
    case 8: case 9: isr &= isr - 1; break;
    case 0x10: if (!AH) { gfx = AL == 4; for (int i = 0; i < 0x4000; i++) M[0xB8000 + i] = 0; } break;
    case 0x16: retZ(1); break;                               // игра только очищает буфер BIOS, он всегда пуст
    case 0x1A: r[CX] = r[DX] = 0; break;
    case 0x20: exited = 1; break; case 0x21: dos(); break; case 0x33: mouse(); break;
    default: lastUnknown = n << 16 | r[AX];
  }
}

// ---------- процессор ----------
static int sov;                                              // префикс сегмента, -1 нет
static u16 eaS, eaO; static u8 md, rg, rm;
static void modrm() {
  u8 b = f8(); md = b >> 6; rg = b >> 3 & 7; rm = b & 7; if (md == 3) return;
  u16 o; int g = DS;
  switch (rm) { case 0: o = r[BX] + r[SI]; break; case 1: o = r[BX] + r[DI]; break; case 2: o = r[BP] + r[SI]; g = SS; break; case 3: o = r[BP] + r[DI]; g = SS; break;
    case 4: o = r[SI]; break; case 5: o = r[DI]; break; case 6: if (md == 0) o = f16(); else { o = r[BP]; g = SS; } break; default: o = r[BX]; }
  if (md == 1) o += (s8)f8(); else if (md == 2) o += f16();
  eaS = s[sov >= 0 ? sov : g]; eaO = o;
}
static inline u8 g8() { return md == 3 ? R8(rm) : rb(eaS, eaO); }
static inline u16 g16() { return md == 3 ? r[rm] : rw(eaS, eaO); }
static inline void p8(u8 v) { if (md == 3) R8(rm) = v; else wb(eaS, eaO, v); }
static inline void p16(u16 v) { if (md == 3) r[rm] = v; else ww(eaS, eaO, v); }
static inline void sz(u32 v, int w) { zf = !(w ? (u16)v : (u8)v); sf = v >> (w ? 15 : 7) & 1; }
static u32 alu(int op, u32 a, u32 b, int w) {
  u32 m = w ? 0xFFFF : 0xFF, t = w ? 15 : 7, v;
  switch (op) {
    case 1: v = a | b; goto lg; case 4: v = a & b; goto lg; case 6: v = a ^ b; lg: cf = of = 0; sz(v, w); return v;
    case 0: case 2: { u32 c = op == 2 ? cf : 0; v = a + b + c; cf = v >> (t + 1) & 1; of = ((a ^ v) & (b ^ v)) >> t & 1; break; }
    default: { u32 c = op == 3 ? cf : 0; v = a - b - c; cf = v >> (t + 1) & 1; of = ((a ^ b) & (a ^ v)) >> t & 1; }
  }
  v &= m; sz(v, w); return v;
}
static u32 inc(u32 a, int d, int w) { u32 c = cf, v = alu(d ? 5 : 0, a, 1, w); cf = c; return v; }
static u32 shf(int op, u32 a, u8 n, int w) {
  u32 t = w ? 15 : 7, m = w ? 0xFFFF : 0xFF; if (!n) return a; u32 o0 = a;
  while (n--) { o0 = a; u32 c;
    switch (op) { case 0: cf = a >> t & 1; a = (a << 1 | cf) & m; break; case 1: cf = a & 1; a = a >> 1 | cf << t; break;
      case 2: c = a >> t & 1; a = (a << 1 | cf) & m; cf = c; break; case 3: c = a & 1; a = a >> 1 | cf << t; cf = c; break;
      case 5: cf = a & 1; a >>= 1; break; case 7: cf = a & 1; a = a >> 1 | (a & 1u << t); break; default: cf = a >> t & 1; a = a << 1 & m; } }
  switch (op) { case 0: case 2: case 4: case 6: of = (a >> t & 1) ^ cf; break; case 7: of = 0; break; case 5: of = o0 >> t & 1; break; default: of = (a >> t ^ a >> (t - 1)) & 1; }
  if (op > 3) sz(a, w); return a;
}
static int cond(int c) { int v; switch (c >> 1) { case 0: v = of; break; case 1: v = cf; break; case 2: v = zf; break; case 3: v = cf | zf; break; case 4: v = sf; break; case 6: v = sf != of; break; default: v = zf | (sf != of); } return v ^ (c & 1); }

static u32 str1(u8 op) {                                     // один шаг строковой команды
  int w = op & 1, d = (df ? -1 : 1) * (w ? 2 : 1); u16 src = s[sov >= 0 ? sov : DS];
  switch (op & 0xFE) {
    case 0xA4: if (w) ww(s[ES], r[DI], rw(src, r[SI])); else wb(s[ES], r[DI], rb(src, r[SI])); r[SI] += d; r[DI] += d; break;
    case 0xA6: if (w) alu(7, rw(src, r[SI]), rw(s[ES], r[DI]), 1); else alu(7, rb(src, r[SI]), rb(s[ES], r[DI]), 0); r[SI] += d; r[DI] += d; break;
    case 0xAA: if (w) ww(s[ES], r[DI], r[AX]); else wb(s[ES], r[DI], AL); r[DI] += d; break;
    case 0xAC: if (w) r[AX] = rw(src, r[SI]); else AL = rb(src, r[SI]); r[SI] += d; break;
    case 0xAE: if (w) alu(7, r[AX], rw(s[ES], r[DI]), 1); else alu(7, AL, rb(s[ES], r[DI]), 0); r[DI] += d; break;
  }
  return 1;
}
static u32 step() {                                          // возвращает «вес» инструкции
  sov = -1; int rep = 0; u8 op; u32 cost = 1;
  for (;;) { op = f8(); if ((op & 0xE7) == 0x26) sov = op >> 3 & 3; else if (op == 0xF3) rep = 1; else break; }
  if (op < 0x40 && (op & 7) < 6) {
    int a = op >> 3, w = op & 1; u32 v;
    switch (op & 7) {
      case 0: modrm(); v = alu(a, g8(), R8(rg), 0); if (a != 7) p8(v); break; case 1: modrm(); v = alu(a, g16(), r[rg], 1); if (a != 7) p16(v); break;
      case 2: modrm(); v = alu(a, R8(rg), g8(), 0); if (a != 7) R8(rg) = v; break; case 3: modrm(); v = alu(a, r[rg], g16(), 1); if (a != 7) r[rg] = v; break;
      case 4: v = alu(a, AL, f8(), 0); if (a != 7) AL = v; break; default: v = alu(a, r[AX], f16(), 1); if (a != 7) r[AX] = v; } (void)w;
    return 1;
  }
  switch (op) {
    case 0x06: case 0x0E: case 0x16: case 0x1E: push(s[op >> 3]); break;
    case 0x07: case 0x17: case 0x1F: s[op >> 3] = pop(); break;
    case 0x40 ... 0x4F: r[op & 7] = inc(r[op & 7], op >> 3 & 1, 1); break;
    case 0x50 ... 0x57: { u16 v = r[op & 7]; if (op == 0x54) v -= 2; push(v); break; }
    case 0x58 ... 0x5F: { u16 v = pop(); r[op & 7] = v; break; }
    case 0x70 ... 0x7F: { s8 d = f8(); if (cond(op & 15)) ip += d; break; }
    case 0x80: { modrm(); u8 a = g8(); u32 v = alu(rg, a, f8(), 0); if (rg != 7) p8(v); break; }
    case 0x81: { modrm(); u16 a = g16(); u32 v = alu(rg, a, f16(), 1); if (rg != 7) p16(v); break; }
    case 0x83: { modrm(); u16 a = g16(); u32 v = alu(rg, a, (u16)(s8)f8(), 1); if (rg != 7) p16(v); break; }
    case 0x84: modrm(); alu(4, g8(), R8(rg), 0); break; case 0x85: modrm(); alu(4, g16(), r[rg], 1); break;
    case 0x86: { modrm(); u8 t = g8(); p8(R8(rg)); R8(rg) = t; break; } case 0x87: { modrm(); u16 t = g16(); p16(r[rg]); r[rg] = t; break; }
    case 0x88: modrm(); p8(R8(rg)); break; case 0x89: modrm(); p16(r[rg]); break; case 0x8A: modrm(); R8(rg) = g8(); break; case 0x8B: modrm(); r[rg] = g16(); break;
    case 0x8C: modrm(); p16(s[rg & 3]); break; case 0x8E: modrm(); s[rg & 3] = g16(); break; case 0x8F: { u16 v = pop(); modrm(); p16(v); break; }
    case 0x90 ... 0x97: { u16 t = r[AX]; r[AX] = r[op & 7]; r[op & 7] = t; break; }
    case 0x98: r[AX] = (s8)AL; break; case 0x99: r[DX] = r[AX] & 0x8000 ? 0xFFFF : 0; break;
    case 0xA0: AL = rb(s[sov >= 0 ? sov : DS], f16()); break; case 0xA1: r[AX] = rw(s[sov >= 0 ? sov : DS], f16()); break;
    case 0xA2: wb(s[sov >= 0 ? sov : DS], f16(), AL); break; case 0xA3: ww(s[sov >= 0 ? sov : DS], f16(), r[AX]); break;
    case 0xA8: alu(4, AL, f8(), 0); break; case 0xA9: alu(4, r[AX], f16(), 1); break;
    case 0xA4 ... 0xA7: case 0xAA ... 0xAF:
      if (!rep) str1(op); else { u32 n = 0; int cmp = (op & 0xFE) == 0xA6 || (op & 0xFE) == 0xAE; while (r[CX]) { str1(op); r[CX]--; n++; if (cmp && !zf) break; } cost += n; } break;
    case 0xB0 ... 0xB7: R8(op & 7) = f8(); break; case 0xB8 ... 0xBF: r[op & 7] = f16(); break;
    case 0xC3: ip = pop(); break;
    case 0xC6: modrm(); { u8 v = f8(); p8(v); } break; case 0xC7: modrm(); { u16 v = f16(); p16(v); } break;
    case 0xCB: ip = pop(); s[CS] = pop(); break;
    case 0xCD: intr(f8()); break; case 0xCF: ip = pop(); s[CS] = pop(); setf(pop()); break;
    case 0xD0: modrm(); p8(shf(rg, g8(), 1, 0)); break; case 0xD1: modrm(); p16(shf(rg, g16(), 1, 1)); break;
    case 0xD2: modrm(); cost += r[CX] >> 2 & 7; p8(shf(rg, g8(), R8(1), 0)); break; case 0xD3: modrm(); cost += r[CX] >> 2 & 7; p16(shf(rg, g16(), R8(1), 1)); break;
    case 0xE2: { s8 d = f8(); if (--r[CX]) ip += d; break; } case 0xE3: { s8 d = f8(); if (!r[CX]) ip += d; break; }
    case 0xE4: AL = in8(f8()); break; case 0xE6: out8(f8(), AL); break;
    case 0xE8: { u16 d = f16(); push(ip); ip += d; break; } case 0xE9: { u16 d = f16(); ip += d; break; } case 0xEB: { s8 d = f8(); ip += d; break; }
    case 0xEC: AL = in8(r[DX]); break; case 0xEE: out8(r[DX], AL); break;
    case 0xF1: if (s[CS] == 0xF000) trap((ip - 1 - 0xE000) >> 2); break;
    case 0xF5: cf ^= 1; break;
    case 0xF6: modrm(); cost = 3; switch (rg) { case 0: { u8 a = g8(); alu(4, a, f8(), 0); cost = 1; break; } case 2: p8(~g8()); cost = 1; break; case 3: { u8 a = g8(); p8(alu(5, 0, a, 0)); cost = 1; break; }
        case 4: r[AX] = AL * g8(); cf = of = AH != 0; cost = 6; break; case 5: { s16 v = (s8)AL * (s8)g8(); r[AX] = v; cf = of = v != (s8)v; cost = 6; break; }
        case 6: { u8 d = g8(); u16 a = r[AX]; cost = 7; if (!d || a / d > 255) { intr(0); break; } AL = a / d; AH = a % d; break; }
        default: { s8 d = g8(); s16 a = r[AX]; cost = 8; if (!d) { intr(0); break; } s32 q = a / d; if (q > 127 || q < -128) { intr(0); break; } s32 m = a % d; AL = q; AH = m; } } break;
    case 0xF7: modrm(); switch (rg) { case 0: { u16 a = g16(); alu(4, a, f16(), 1); break; } case 2: p16(~g16()); break; case 3: { u16 a = g16(); p16(alu(5, 0, a, 1)); break; }
        case 4: { u32 v = r[AX] * (u32)g16(); r[AX] = v; r[DX] = v >> 16; cf = of = r[DX] != 0; cost = 9; break; } case 5: { s32 v = (s16)r[AX] * (s32)(s16)g16(); r[AX] = v; r[DX] = (u32)v >> 16; cf = of = v != (s16)v; cost = 9; break; }
        case 6: { u16 d = g16(); u32 a = (u32)r[DX] << 16 | r[AX]; cost = 11; if (!d || a / d > 0xFFFF) { intr(0); break; } r[AX] = a / d; r[DX] = a % d; break; }
        default: { s16 d = g16(); s32 a = (s32)((u32)r[DX] << 16 | r[AX]); cost = 12; if (!d || (a == (s32)0x80000000 && d == -1)) { intr(0); break; } s32 q = a / d; if (q > 32767 || q < -32768) { intr(0); break; } s32 m = a % d; r[AX] = q; r[DX] = m; } } break;
    case 0xF8: cf = 0; break; case 0xF9: cf = 1; break; case 0xFA: iff = 0; break; case 0xFB: iff = 1; break; case 0xFC: df = 0; break; case 0xFD: df = 1; break;
    case 0xFE: modrm(); p8(inc(g8(), rg & 1, 0)); break;
    case 0xFF: modrm(); switch (rg) { case 0: p16(inc(g16(), 0, 1)); break; case 1: p16(inc(g16(), 1, 1)); break; case 2: { u16 t = g16(); push(ip); ip = t; break; }
        case 4: ip = g16(); break; case 5: { u16 o = rw(eaS, eaO), g = rw(eaS, eaO + 2); ip = o; s[CS] = g; break; } default: push(g16()); } break;
    default: lastUnknown = 0xFF0000 | op;
  }
  return cost;
}

// ---------- интерфейс со страницей ----------
static u8 load[0x40000];
X u8 *loadBuf() { return load; }
X u32 *screen() { return fb; }
X float *audio() { return ab; }
X u32 audioLen() { return abn; }
X void audioClear() { abn = 0; }
X void audioRate(u32 hz) { aRate = hz; }
X void speed(u32 kips) { ipt = (u32)(1193182ull * 65536 / (kips * 1000ull)); }   // тысяч инструкций в секунду
X u32 state() { return exited; }
X u32 unknown() { return lastUnknown; }
X void key(u32 sc) { u8 n = (kh + 1) & 63; if (n != kt) { kq[kh] = sc; kh = n; if (nextEv > clk) nextEv = clk; } }
X void mouseMove(s32 x, s32 y) { mdx += x; mdy += y; }
X void mouseBtn(u32 b) { mbtn = b; }
X void joy(u32 on, u32 x, u32 y, u32 b) { joyOn = on; joyX = x; joyY = y; joyB = b; }
X u32 filesVer() { return fver; }
X u32 fileCount() { return NF; }
X char *fileName(u32 i) { return F[i].used ? F[i].name : 0; }
X u32 fileLen(u32 i) { return F[i].len; }
X u8 *fileData(u32 i) { return F[i].data; }
X s32 fileNew(u32 len) { for (int i = 0; i < NF; i++) if (!F[i].used) { F[i].used = 1; F[i].len = len > FMAX ? FMAX : len; return i; } return -1; }
X char *fileNameBuf(u32 i) { return F[i].name; }
X void fileDel(u32 i) { F[i].used = 0; fver++; }

X int boot(u32 len) {                                        // EXE лежит в load
  u16 *h = (u16 *)load; if (len < 64 || h[0] != 0x5A4D) return 0;
  u32 size = (h[2] - (h[1] ? 1 : 0)) * 512 + h[1], hd = h[4] * 16; if (size > len) size = len; if (hd > size) return 0;
  for (u32 i = 0; i < sizeof M; i++) M[i] = 0; for (int i = 0; i < 8; i++) r[i] = 0;
  for (int i = 0; i < 256; i++) { u32 a = 0xFE000 + i * 4; M[a] = 0xF1; M[a + 1] = 0xCF; *(u16 *)(M + i * 4) = 0xE000 + i * 4; *(u16 *)(M + i * 4 + 2) = 0xF000; }
  u16 psp = 0x800, base = psp + 16;
  M[psp * 16] = 0xCD; M[psp * 16 + 1] = 0x20;
  for (u32 i = hd; i < size; i++) M[base * 16 + i - hd] = load[i];
  s[DS] = s[ES] = psp; s[SS] = base + h[7]; r[SP] = h[8]; s[CS] = base + h[11]; ip = h[10]; iff = 1; cf = zf = sf = df = of = 0;
  irr = isr = 0; clk = 0; nextLine = 76; nextT0 = 65536; nextAu = 24; line = 0; t0rel = 65536; t0hi = 0; p61 = 0; kh = kt = 0; kNext = 0; exited = 0; lastUnknown = 0; abn = 0; gfx = 0; recalc(); return 1;
}
X u32 run(u32 us) {                                          // отработать столько микросекунд машинного времени
  u64 end = clk + (u64)us * 1193182 / 1000000; u32 n = 0;
  while (clk < end && !exited) {
    if (clk >= nextEv) events();
    if (iff && irr) { if ((irr & 1) && !(isr & 1)) { irr &= ~1; isr |= 1; intr(8); } else if ((irr & 2) && !(isr & 3)) { irr &= ~2; isr |= 2; intr(9); } }
    frac += ipt * step(); clk += frac >> 16; frac &= 0xFFFF; n++;
  }
  return n;
}
