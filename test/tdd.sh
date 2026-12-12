#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$PWD
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
cxx=g++
cd "$build"
flags='-std=c++11 -O0 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-pie --coverage'
$cxx $flags -ffreestanding -fno-exceptions -fno-rtti -c "$root/src/neith.cpp" -o neith.o
$cxx $flags -no-pie -I"$root/src" "$root/test/protocol.cpp" neith.o -o protocol
./protocol
gcov -b -c neith.gcno
cd "$root"
sh test/run.sh
