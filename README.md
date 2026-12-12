# NEITH — Universal Mesh Networking

**Small by design. Not by optimization.**

First public source preview: **1.0.0-preview.1** — 12 December 2026.

NEITH is a small freestanding C++11 mesh network layer over the Radio byte contract. It provides bounded, best-effort unicast and broadcast across participating nodes without a central router. The default profile is designed for constrained devices; larger laboratory profiles are separate builds.

**Status: experimental, isolated NULL / LocalLink evaluation only.** This is a public source milestone, not production qualification or approval for public RF/Cybernet forwarding.

## Start here

- [Release notes and operating limits](RELEASE.md)
- [Public application contract](src/neith.h)
- [Radio byte contract](src/radio.h)
- [Wire protocol](NEITH.md)
- [Identity — The Embrace](design/identity/README.md)
- [Source readability review](REVIEW.md) — requalification pending
- [RC3 qualification evidence](qualification/rc3/REPORT.md)

    sh test/rc3.sh
    python3 test/lab/suite.py --profile smoke --output results-preview-smoke

The protocol test is expected to pass on the measured host. The full qualification and smoke matrix retain the cold-restart integrity gate and are known to fail it. A successful send means local acceptance, not remote delivery.

## Measured RC3 baseline

Small x86-64 freestanding object: 3736 bytes text, 840 bytes BSS, no heap; excludes stack, caller buffers and target Radio. 40/40 independent protocol scenarios passed. Full laboratory matrix: 28/29 cases met their integrity/baseline gates; cold churn failed with one duplicate. No approved delivery/capacity SLA, production security approval, real RF acceptance or real 24h endurance.

See [release notes](RELEASE.md) for precise evidence and limitations.
