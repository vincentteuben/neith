#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
c++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie -Isrc src/neith.cpp test/protocol_rc2.cpp -o "$build/protocol"
"$build/protocol"
c++ -std=c++11 -Os -Wall -Wextra -Werror -ffreestanding -fno-exceptions -fno-rtti -c src/neith.cpp -o "$build/core.o"
size "$build/core.o"
nm -u "$build/core.o"
python3 -m unittest discover -s test/lab -p 'test_*.py'
