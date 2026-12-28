#!/bin/sh
# Нужны clang, wasm-ld (LLVM) и python3. Собирает две страницы из src/:
#   elite.html  игра внутри (из elite.bin)
#   index.html  сайт для GitHub Pages, без игры: elite.bin выбирает пользователь
set -e
cd "$(dirname "$0")"
python3 - <<'P'
b = open('elite.bin', 'rb').read()
assert len(b) == 98592, 'Это не тот elite.bin'
open('game.h', 'w').write('static const u8 BIN[] = {' + ','.join(map(str, b)) + '};\n')
P
wasm() {
  clang --target=wasm32 -O3 -nostdlib -fno-builtin -fvisibility=hidden -Wl,--no-entry -Wl,--export-dynamic \
    -Wl,-z,stack-size=65536 -Wl,--strip-all "$@" src/pc.c
}
wasm -DGAME -o pc.wasm
wasm -o site.wasm
python3 - <<'P'
import base64
page = open('src/index.html').read()
def build(name, wasm, changes=()):
    s = page
    for a, b in [('@WASM@', base64.b64encode(open(wasm, 'rb').read()).decode()), *changes]:
        assert s.count(a) == 1, a
        s = s.replace(a, b)
    open(name, 'w').write(s)
build('elite.html', 'pc.wasm')
build('index.html', 'site.wasm', [('E.boot();', 'E.boot();U().set(game,E.gameAt());'), ('\n}</script>', '\n' + open('src/site.js').read() + '}</script>')])
P
rm -f game.h pc.wasm site.wasm
