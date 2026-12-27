#!/bin/sh
# Нужны clang и wasm-ld (LLVM). Результат: docs/core.js
set -e
cd "$(dirname "$0")"
clang --target=wasm32 -O3 -nostdlib -fno-builtin -fvisibility=hidden -Wl,--no-entry -Wl,--export-dynamic \
  -Wl,-z,stack-size=65536 -Wl,--strip-all -o pc.wasm src/pc.c
{ echo '// Сгенерировано build.sh из src/pc.c: pc.wasm в base64.'; printf 'window.PC_WASM="'; base64 < pc.wasm | tr -d '\n'; echo '";'; } > docs/core.js
