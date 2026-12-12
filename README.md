# NEITH RC2 — Universal Mesh Networking

**Small by design. Not by optimization.**

12 December 2026 — isolated NULL / LocalLink release candidate. Same public contract and v0.1 wire protocol as RC1. The default profile now prioritizes bounded multi-source duplicate suppression and FIFO receive buffering over the original tiny RAM goal.

- [RC2 changes and open acceptance gates](RC2.md)
- [Public contract](src/neith.h)
- [Radio byte contract](src/radio.h)
- [Protocol and architecture](NEITH.md)
- [RC1 qualification evidence](test/lab/results/REPORT.md)
- [Historical RC1 integration](RC1.md)
- [Identity host experiment](identity/IDENTITY.md)

    sh test/rc2.sh
    python3 test/lab/suite.py --profile smoke --output results-rc2-smoke

C++11 freestanding core; no heap or additional runtime dependency. Host laboratory alone uses Python and hosted C++.

No public transport approval, authenticated commands, guaranteed delivery or automatic OTA. NEITH 1.0.0 remains on hold pending qualification.
