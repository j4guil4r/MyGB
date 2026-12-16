#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if ! command -v em++ >/dev/null 2>&1; then
    if [[ -f "$HOME/emsdk/emsdk_env.sh" ]]; then
        # shellcheck disable=SC1091
        source "$HOME/emsdk/emsdk_env.sh" >/dev/null
    else
        echo "Error: 'em++' no está en el PATH y no se encontró \$HOME/emsdk/emsdk_env.sh." >&2
        exit 1
    fi
fi

mkdir -p "$SCRIPT_DIR/web"

CORE_SOURCES=(
    "$SCRIPT_DIR/src/cpu.cpp"
    "$SCRIPT_DIR/src/bus.cpp"
    "$SCRIPT_DIR/src/ppu.cpp"
    "$SCRIPT_DIR/src/cartridge.cpp"
    "$SCRIPT_DIR/src/mbc/mbc1.cpp"
    "$SCRIPT_DIR/src/mbc/mbc3.cpp"
    "$SCRIPT_DIR/src/apu.cpp"
)

em++ \
    -O3 \
    -std=c++20 \
    -Wall -Wextra -Wpedantic \
    -fwasm-exceptions \
    -I"$SCRIPT_DIR/src" \
    "${CORE_SOURCES[@]}" \
    "$SCRIPT_DIR/src/wasm_api.cpp" \
    -sMODULARIZE=1 \
    -sEXPORT_NAME=createMyGBModule \
    -sALLOW_MEMORY_GROWTH=1 \
    -sENVIRONMENT=web \
    -sEXPORTED_FUNCTIONS=_gb_init,_gb_load_rom,_gb_step_frame,_gb_get_framebuffer,_gb_set_button,_gb_get_audio_samples,_malloc,_free \
    -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU32,HEAPF32 \
    -o "$SCRIPT_DIR/web/mygb.js"

echo "Build WebAssembly completado: web/mygb.js y web/mygb.wasm"
