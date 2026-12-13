#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
cxx=${CXX:-c++}
flags='-std=c++11 -Os -Wall -Wextra -Werror -pedantic -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics'
$cxx $flags -fstack-usage -c src/neith.cpp -o "$build/neith.o"
size "$build/neith.o"
nm -u "$build/neith.o"
for n in 0 1 2 3; do
  $cxx $flags -Dneith_init=n${n}_init -Dneith_update=n${n}_update \
    -Dneith_unicast=n${n}_unicast -Dneith_broadcast=n${n}_broadcast \
    -Dneith_receive=n${n}_receive -Dneith_restart=n${n}_restart \
    -Dneith_init_managed=n${n}_init_managed -Dneith_stats=n${n}_stats \
    -Dradio_tx=n${n}_tx -Dradio_rx=n${n}_rx \
    -c src/neith.cpp -o "$build/n$n.o"
done
$cxx -std=c++11 -Wall -Wextra -Werror -Isrc test/null.cpp "$build"/n[0-3].o -o "$build/null"
"$build/null"
