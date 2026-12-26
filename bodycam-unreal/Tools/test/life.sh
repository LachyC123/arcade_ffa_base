#!/bin/sh
# usage: life.sh <folder> [dice] [seconds] [1 point the gun at friends, 2 follow them, 3 walk into them] [say everything]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-life}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O2 -g -w"; [ -n "$SAN" ] && F="$F -fsanitize=$SAN"
printf 'all: %s/life\n%s/life: %s/life.o $(patsubst %s/%%.cpp,%s/%%.o,$(wildcard %s/*.cpp))\n\tclang++ %s -o $@ $^\n%s/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n%s/life.o: life.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n' "$B" "$B" "$B" "$C" "$B" "$C" "$F" "$B" "$C" "$C" "$F" "$B" "$C" "$F" | make -s -j4 -f - all; "$B/life" "${2:-5}" "${3:-240}" ${4:-0} $5
