#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
cxx=${CXX:-c++}
flags='-std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie'
for n in 0 1 2 3; do
  $cxx $flags -ffreestanding -fno-exceptions -fno-rtti -Dneith_init=n${n}_init -Dneith_update=n${n}_update \
    -Dneith_unicast=n${n}_unicast -Dneith_broadcast=n${n}_broadcast -Dneith_receive=n${n}_receive \
    -Dradio_tx=n${n}_tx -Dradio_rx=n${n}_rx -c src/neith.cpp -o "$build/n$n.o"
done
$cxx $flags -no-pie -Isrc defqon/soak.cpp "$build"/n[0-3].o -o "$build/soak"
"$build/soak"
