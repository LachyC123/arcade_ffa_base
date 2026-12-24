#!/bin/sh
# Plays the same scenes in the web game's code and in the C++ core and compares every number. usage: run.sh <scene> [build folder] [tolerance]
set -e; cd "$(dirname "$0")"; B=${2:-/tmp/hw-test}; mkdir -p "$B"
node --import ./hooks.mjs "$1.mjs" > "$B/$1.web.txt" & W=$!
clang++ -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -o "$B/$1" "$1.cpp" ../../Source/HaldenWorks/Core/*.cpp; "$B/$1" > "$B/$1.core.txt"; wait $W
python3 same.py "$B/$1.web.txt" "$B/$1.core.txt" ${3:-1e-5}
