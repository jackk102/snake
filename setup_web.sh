#!/bin/bash
# Installs Emscripten (the C -> WebAssembly compiler) and builds Raylib for the browser.
# Needs git, python3 and an internet connection. Takes several minutes the first time.
set -e

mkdir -p deps

if [ ! -d deps/emsdk ]; then
    git clone --depth 1 https://github.com/emscripten-core/emsdk.git deps/emsdk
fi
(cd deps/emsdk && ./emsdk install latest && ./emsdk activate latest)

# Raylib for the web is built from its own copy of the source, so it never
# mixes with the desktop build in deps/raylib.
if [ ! -d deps/raylib-web ]; then
    git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git deps/raylib-web
fi

# shellcheck disable=SC1091
source deps/emsdk/emsdk_env.sh
make -C deps/raylib-web/src PLATFORM=PLATFORM_WEB -B

echo
echo "Web tools are ready. Now run:   ./build_web.sh"
