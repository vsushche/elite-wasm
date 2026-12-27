#!/bin/sh
# Нужны clang, wasm-ld (LLVM) и python3.
#   ./build.sh            -> docs/core.js: эмулятор без игры
#   ./build.sh elite.bin  -> elite.html: один файл, игра внутри WASM. Только для себя, в git не попадает
set -e
GAME=${1:+$(realpath "$1")}
cd "$(dirname "$0")"
if [ -n "$GAME" ]; then
  python3 - "$GAME" <<'P'
import sys
b = open(sys.argv[1], 'rb').read()
assert len(b) == 98592, 'Это не elite.bin'
open('game.h', 'w').write('static const u8 BIN[] = {' + ','.join(map(str, b)) + '};\n')
P
fi
clang --target=wasm32 -O3 -nostdlib -fno-builtin -fvisibility=hidden -Wl,--no-entry -Wl,--export-dynamic \
  -Wl,-z,stack-size=65536 -Wl,--strip-all ${GAME:+-DGAME} -o pc.wasm src/pc.c
core() { echo '// Сгенерировано build.sh из src/pc.c: pc.wasm в base64.'; printf 'window.PC_WASM="'; base64 < pc.wasm | tr -d '\n'; echo '";'; }
if [ -n "$GAME" ]; then
  { core; echo 'window.GAME_INSIDE=true;'; } > core.tmp
  python3 - <<'P'
s = open('docs/index.html').read(); tag = '<script src="core.js"></script>'
assert s.count(tag) == 1
open('elite.html', 'w').write(s.replace(tag, '<script>\n' + open('core.tmp').read() + '</script>'))
P
  rm -f core.tmp game.h
else core > docs/core.js; fi
