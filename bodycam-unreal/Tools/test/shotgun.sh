#!/bin/sh
# What one load does, and what soldiers do with the gun. usage: shotgun.sh <folder> hit [tries] | shotgun.sh <folder> war [dice] [seconds]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-shotgun}; shift; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O2 -g -w"
printf 'all: %s/shotgun\n%s/shotgun: %s/shotgun.o $(patsubst %s/%%.cpp,%s/%%.o,$(wildcard %s/*.cpp))\n\tclang++ %s -o $@ $^\n%s/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n%s/shotgun.o: shotgun.cpp $(wildcard *.h) $(wildcard %s/*.h)\n\tclang++ %s -c -o $@ $<\n' "$B" "$B" "$B" "$C" "$B" "$C" "$F" "$B" "$C" "$C" "$F" "$B" "$C" "$F" | make -s -j4 -f - all; "$B/shotgun" "$@"
