#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$PWD
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
cxx=g++
common='-std=c++11 -O0 -g -Wall -Wextra -Werror -pedantic'
core='-ffreestanding -fno-exceptions -fno-rtti'
mkdir "$build/sanitize" "$build/coverage"
cd "$build/sanitize"
$cxx $common $core -fsanitize=address,undefined -fno-pie --coverage -c "$root/src/neith.cpp" -o neith.o
$cxx $common -fsanitize=address,undefined -fno-pie --coverage -no-pie -I"$root/src" "$root/test/protocol.cpp" neith.o -o protocol
./protocol
gcov -b -c neith.gcno
cd "$build/coverage"
$cxx $common $core --coverage -c "$root/src/neith.cpp" -o neith.o
$cxx $common --coverage -I"$root/src" "$root/test/protocol.cpp" neith.o -o protocol
./protocol
gcov -b -c neith.gcno
cd "$root"
sh test/run.sh
