#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
large="-DNEITH_SOURCES=2048 -DNEITH_INBOX=16 -DNEITH_RX_BUDGET=4096 -DNEITH_NEIGHBORS=128"
c++ -std=c++11 -Wall -Wextra -Werror $large -fsanitize=address,undefined -fno-pie -no-pie -Isrc src/neith.cpp test/protocol_rc3.cpp -o "$build/protocol"
"$build/protocol"
for profile in small large; do
    flags=""
    if [ "$profile" = large ]; then flags="$large"; fi
    c++ -std=c++11 -Os -Wall -Wextra -Werror -ffreestanding -fno-exceptions -fno-rtti $flags -c src/neith.cpp -o "$build/$profile.o"
    size "$build/$profile.o"
    nm -u "$build/$profile.o"
done
c++ -std=c++11 -Wall -Wextra -Werror -Isrc src/neith.cpp test/small_rc3.cpp -o "$build/small"
"$build/small"
python3 -m unittest discover -s test/lab -p 'test_*.py'
