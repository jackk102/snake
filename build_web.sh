#!/bin/bash
# Compiles the game to WebAssembly (web/index.html + index.js + index.wasm).
set -e

# shellcheck disable=SC1091
source deps/emsdk/emsdk_env.sh
make web

echo
echo "Built web/index.html."
echo "Test it:        make serve        then open http://localhost:8080"
echo "Zip for itch:   make itch"
