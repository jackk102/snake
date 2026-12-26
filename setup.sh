#!/bin/sh
# Builds the Raylib library for the DESKTOP version (needs git, make and a C compiler).
# macOS: install the command line tools first (a pop-up appears the first time you use git).
set -e

mkdir -p deps
if [ ! -d deps/raylib ]; then
    git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git deps/raylib
fi
make -C deps/raylib/src PLATFORM=PLATFORM_DESKTOP

echo
echo "Raylib is ready. Now run:   make run"
