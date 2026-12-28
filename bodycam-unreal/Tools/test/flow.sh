#!/bin/sh
# Menu, match, pause and back, with every use of memory watched. usage: flow.sh [build folder] [dice]
set -e; cd "$(dirname "$0")"; B=${1:-/tmp/hw-flow}; mkdir -p "$B"; C=../../Source/HaldenWorks/Core; F="-std=c++20 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
ls $C/*.cpp flow.cpp | while read f; do o="$B/$(basename "$f" .cpp).o"; if [ ! -f "$o" ] || [ -n "$(find $C stage.h lib.h "$f" -newer "$o" -name '*.[hc]*' | grep -E "\.h$|$(basename "$f")" | head -1)" ]; then echo "$f $o"; fi; done | CXX=${CXX:-g++} xargs -P 4 -L 1 sh -c "${CXX:-g++} $F -c -o \$1 \$0"
${CXX:-g++} -fsanitize=address,undefined -o "$B/flow" "$B"/*.o; (for k in 1 2; do "$B/flow" ${2:-5} $k & done; wait)
