#!/bin/sh
# Plays the same scenes in the web game's code and in the C++ core and compares every number. usage: run.sh <scene> [build folder] [tolerance]
set -e; cd "$(dirname "$0")"; B=${2:-/tmp/hw-test}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O1 -Wall -Wextra -Wno-missing-field-initializers"
node --import ./hooks.mjs "$1.mjs" > "$B/$1.web.txt" & W=$!
printf 'O=%s\nSRC=$(wildcard %s/*.cpp)\n$(O)/%s: $(O)/t_%s.o $(patsubst %s/%%.cpp,$(O)/%%.o,$(SRC))\n\tclang++ -o $@ $^\n$(O)/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n$(O)/t_%s.o: %s.cpp $(wildcard *.h) $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n' "$B" "$C" "$1" "$1" "$C" "$C" "$C" "$F" "$1" "$1" "$C" "$F" | make -s -j4 -f - "$B/$1"; "$B/$1" > "$B/$1.core.txt"; wait $W
python3 same.py "$B/$1.web.txt" "$B/$1.core.txt" ${3:-1e-5}
