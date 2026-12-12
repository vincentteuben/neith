#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# Keep the independent legacy oracle, small build, and the new managed tests.
sh test/rc3.sh
