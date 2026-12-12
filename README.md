# NEITH — Universal Mesh Networking

**Small by design. Not by optimization.**

Current development candidate: **1.0.0-rc.4**. Release qualification: **HOLD** pending CI and physical acceptance.

NEITH is a small freestanding C++11 mesh layer over the Radio byte contract. RC4 adds an explicit managed profile with persistent transmit/replay records, bounded origin/forward budgets and mandatory group authentication. The original interface remains an experimental legacy profile, not a secure fallback.

Only isolated, authorized NULL / LocalLink evaluation is permitted. No public RF/Cybernet forwarding, remote command execution or OTA.

- [RC4 candidate and acceptance plan](RC4.md)
- [RC3 source preview and historical measurements](RELEASE.md)
- [Public application contract](src/neith.h)
- [Radio byte contract](src/radio.h)
- [Legacy wire protocol](NEITH.md)
- [Identity — The Embrace](design/identity/README.md)
- [Previous readability review](REVIEW.md)
- [RC3 qualification evidence](qualification/rc3/REPORT.md)

    sh test/rc4.sh
    python3 test/lab/suite.py --profile smoke --output results-rc4-smoke

The host laboratory uses OpenSSL and a public fixture key; neither is linked into the freestanding core. Historical RC3 results are not RC4 results. No production license or release tag is implied.
