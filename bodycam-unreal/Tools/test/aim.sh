#!/bin/sh
# usage: aim.sh <folder> [moves.hwb]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-aim}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O2 -g -w"; X=clang++; [ -n "$SAN" ] && F="-std=c++20 -O1 -g -w -fsanitize=address,undefined" && X=g++
printf 'all: %s/aim\n%s/aim: %s/aim.o $(patsubst %s/%%.cpp,%s/%%.o,$(wildcard %s/*.cpp))\n\t%s %s -o $@ $^\n%s/%%.o: %s/%%.cpp $(wildcard %s/*.h)\n\t%s %s -c -o $@ $<\n%s/aim.o: aim.cpp $(wildcard %s/*.h)\n\t%s %s -c -o $@ $<\n' "$B" "$B" "$B" "$C" "$B" "$C" "$X" "$F" "$B" "$C" "$C" "$X" "$F" "$B" "$C" "$X" "$F" | make -s -j4 -f - all; "$B/aim" "$2"
