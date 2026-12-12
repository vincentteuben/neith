# NEITH RC3 — Universal Mesh Networking

**Small by design. Not by optimization.**

12 December 2026 — isolated NULL / LocalLink candidate.

- [RC3 design and qualification boundary](RC3.md)
- [Public contract](src/neith.h)
- [Radio byte contract](src/radio.h)
- [Wire protocol](NEITH.md)
- [RC2 evidence](qualification/rc2/REPORT.md)
- [RC1 evidence](test/lab/results/REPORT.md)

    sh test/rc3.sh
    python3 test/lab/suite.py --profile smoke --output results-rc3-smoke

C++11 freestanding. The small default and larger laboratory profile have different resource limits. No public forwarding, guaranteed delivery, authenticated command or OTA approval. Release 1.0.0 remains gated by actual qualification.
