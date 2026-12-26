#!/bin/sh
# usage: sound.sh <folder> [seconds] [dice] [sanitize]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-sound}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O2 -g -w"; [ -n "$4" ] && F="$F -fsanitize=$4"
printf 'all: %s/sound\n%s/sound: %s/sound.o $(patsubst %s/%%.cpp,%s/%%.o,$(wildcard %s/*.cpp))\n\tclang++ %s -o $@ $^\n%s/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n%s/sound.o: sound.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n' "$B" "$B" "$B" "$C" "$B" "$C" "$F" "$B" "$C" "$C" "$F" "$B" "$C" "$F" | make -s -j4 -f - all; "$B/sound" "$B" ${2:-60} ${3:-5} > /dev/null
