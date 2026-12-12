#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
case "${1:-}" in
    ""|--core-only) ;;
    *) echo "usage: sh test/rc1.sh [--core-only]" >&2; exit 2 ;;
esac
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
sh test/tdd.sh
python3 test/mutation.py
c++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie defqon/cache.cpp -o "$build/cache"
"$build/cache"
sh defqon/run-edge.sh
sh defqon/run.sh > "$build/soak.csv"
cat "$build/soak.csv"
# Workload delivery loss is an explicit known limitation, not an assertion of reliability.
python3 - "$build/soak.csv" <<'PY'
import csv, sys
with open(sys.argv[1]) as f:
    rows = list(csv.DictReader(f))
assert len(rows) == 7
assert sum(int(r["offered"]) for r in rows) == 59040
assert all(int(r["accepted"]) == int(r["offered"]) for r in rows)
assert all(int(r[k]) == 0 for r in rows for k in ("invalid", "duplicate", "queue_drops"))
PY
if [ "${1:-}" != --core-only ]; then
    PYTHONDONTWRITEBYTECODE=1 python3 identity/test_model.py
fi
echo "PASS RC1 local laboratory checks"
