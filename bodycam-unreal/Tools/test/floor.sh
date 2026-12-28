#!/bin/sh
# usage: floor.sh <folder> [dice] [seconds] [1 point the gun at friends, 2 follow them, 3 walk into them] [say everything]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-floor}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O2 -g -w"; [ -n "$SAN" ] && F="$F -fsanitize=$SAN"
printf 'all: %s/floor\n%s/floor: %s/floor.o $(patsubst %s/%%.cpp,%s/%%.o,$(wildcard %s/*.cpp))\n\tclang++ %s -o $@ $^\n%s/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n%s/floor.o: floor.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n' "$B" "$B" "$B" "$C" "$B" "$C" "$F" "$B" "$C" "$C" "$F" "$B" "$C" "$F" | make -s -j4 -f - all; "$B/floor" ${2:-5} ${3:-0} ${4:-0} ${5:-0}
