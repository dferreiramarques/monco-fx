#!/usr/bin/env sh
# Build the monco-fx engine as one self-contained JS file (WebAssembly embedded) for browsers.
# Needs Emscripten: source emsdk_env.sh first (or set EMXX to the em++ command).
# Output: bin/wasm/monco-fx.js, which defines the async factory `MoncoFX()`.
set -e
cd "$(dirname "$0")/.."
mkdir -p bin/wasm
"${EMXX:-em++}" -O3 -std=c++17 engine/monco_fx.cpp -o bin/wasm/monco-fx.js \
  -sMODULARIZE=1 -sEXPORT_NAME=MoncoFX -sSINGLE_FILE=1 \
  -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,worker,node \
  -sEXPORTED_FUNCTIONS=_mfx_version,_mfx_api_version,_mfx_catalog_json,_mfx_create,_mfx_destroy,_mfx_param_count,_mfx_set_param,_mfx_get_param,_mfx_set_sample_rate,_mfx_reset,_mfx_process,_mfx_tail_samples,_mfx_set_streaming,_malloc,_free \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,lengthBytesUTF8,HEAPF32 \
  -fno-exceptions
echo "bin/wasm/monco-fx.js ($(wc -c < bin/wasm/monco-fx.js) bytes)"
