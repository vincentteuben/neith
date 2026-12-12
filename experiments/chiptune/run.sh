#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT HUP INT TERM
cxx=${CXX:-c++}
"$cxx" -std=c++11 -O2 -Wall -Wextra -Isrc -c src/neith.cpp -o "$out/tx.o"
"$cxx" -std=c++11 -O2 -Wall -Wextra -Isrc \
  -Dneith_init=rx_neith_init -Dneith_update=rx_neith_update \
  -Dneith_unicast=rx_neith_unicast -Dneith_broadcast=rx_neith_broadcast \
  -Dneith_receive=rx_neith_receive -Dneith_restart=rx_neith_restart \
  -Dneith_init_managed=rx_neith_init_managed -Dneith_stats=rx_neith_stats \
  -Dradio_tx=rx_radio_tx -Dradio_rx=rx_radio_rx \
  -c src/neith.cpp -o "$out/rx.o"
"$cxx" -std=c++11 -O2 -Wall -Wextra -Isrc \
  experiments/chiptune/stream.cpp "$out/tx.o" "$out/rx.o" -o "$out/stream"
dest=$(pwd)/chiptune-output
mkdir -p "$dest"
"$out/stream" "$dest/raw.wav" "$dest/neith.wav"
