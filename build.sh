#!/bin/sh
# Needs clang, wasm-ld (LLVM) and python3. Builds a single index.html page
# with the game inside from src/ and elite.bin.
set -e
cd "$(dirname "$0")"
python3 - <<'P'
b = open('elite.bin', 'rb').read()
assert len(b) == 98592, 'This is not the expected elite.bin'
open('game.h', 'w').write('static const u8 BIN[] = {' + ','.join(map(str, b)) + '};\n')
P
clang --target=wasm32 -O3 -nostdlib -fno-builtin -fvisibility=hidden -Wl,--no-entry -Wl,--export-dynamic \
  -Wl,-z,stack-size=65536 -Wl,--strip-all -o pc.wasm src/pc.c
python3 - <<'P'
import base64
s = open('src/index.html').read()
assert s.count('@WASM@') == 1
open('index.html', 'w').write(s.replace('@WASM@', base64.b64encode(open('pc.wasm', 'rb').read()).decode()))
P
rm -f game.h pc.wasm
