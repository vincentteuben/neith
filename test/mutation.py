#!/usr/bin/env python3
"""Seven deliberately broken variants, compiled and exercised locally only."""
import pathlib
import subprocess
import tempfile
import resource

resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
root = pathlib.Path(__file__).resolve().parents[1]
src = (root / "src/neith.cpp").read_text()
# Historical TDD/RC1 source patterns; use the matching frozen revision.
mutations = {
    "CRC wrong polynomial": ("crc ^= 0x1021", "crc ^= 0x1020"),
    "forward without hop decrement": ("uint8_t(hops - 1)", "uint8_t(hops)"),
    "no duplicate suppression": ("if( already_seen(source, id) ) return;", "(void)already_seen(source, id);"),
    "overwrite full mailbox": ("if( node.occupied ) return false;", "if( false ) return false;"),
    "accept oversized payload": ("count > NEITH_MAX_PAYLOAD", "count > NEITH_MAX_PAYLOAD + 1"),
    "wrong RX budget": ("i < 1024 && radio_rx(byte)", "i < 1023 && radio_rx(byte)"),
    "wrong broadcast destination": ("tx.field( destination, 8 );", "tx.field( 0, 8 );"),
}
with tempfile.TemporaryDirectory() as d:
    p = pathlib.Path(d)
    def run(source):
        (p / "mutant.cpp").write_text(source)
        subprocess.run(["g++", "-std=c++11", "-O0", "-I" + str(root / "src"),
                        str(p / "mutant.cpp"), str(root / "test/protocol.cpp"),
                        "-o", str(p / "mutant")], check=True)
        return subprocess.run([str(p / "mutant")], cwd=p, capture_output=True, text=True)
    assert run(src).returncode == 0, "Control must pass"
    killed = 0
    for name, (a, b) in mutations.items():
        assert src.count(a) == 1, name
        result = run(src.replace(a, b))
        assert result.returncode == -6 and "Assertion" in result.stderr, name
        print("KILLED", name)
        killed += 1
    print("PASS", killed, "/", len(mutations), "selected mutants")
