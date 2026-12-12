# NEITH 1.0.0-preview.1 — first public source preview

12 December 2026

## Release decision

GO for public source disclosure and isolated experimental evaluation. HOLD for production 1.0.0, unattended public forwarding, authenticated command execution and OTA. The project owner's willingness to accept performance limits is not a waiver of integrity or safety requirements. The preview suffix is deliberate. No production qualification gate is removed or reclassified as passed. This document records a source milestone, not a signed human acceptance or a GitHub Release/tag.

## Scope

- Freestanding C++11 network layer using the Radio byte contract.
- Five original application calls and optional retained-RAM restart.
- Best-effort unicast/broadcast; bounded forwarding with a 16-hop budget.
- Fixed-size resource profiles, no heap. Small: 8 source windows, 1 inbox slot, 4 neighbors. Laboratory profile is larger and must not be conflated with embedded measurements.
- NEITH visual identity, including 64x64 1bpp bitmap.

## Measured evidence

Tested RC3 commit: 6b8515b991e23a0b7f0698bd5c22214e3e0d177c.
The source blobs on main match the tested core:
- neith.cpp: df7c1528d93e3a6eedab60013224e6354f80f3fd
- neith.h: 7611b30da6d85b531e1b88c8a3f5ca4b2443096f
- radio.h: d9a1116035f40e4df6fc6007081b7438aea0c197

[Completed RC3 CI](https://github.com/vincentteuben/neith/actions/runs/49011955183), [full job](https://github.com/vincentteuben/neith/actions/runs/49011955183/job/150753106289), [archived report](qualification/rc3/REPORT.md). The archived report predates completion of the full job; the results below supplement it.

| Measurement | Result |
| --- | --- |
| Independent protocol scenarios | 40/40 pass, ASan/UBSan |
| Laboratory unit tests | 4 pass |
| Isolated controls | 9 pass |
| Small profile object (x86-64) | 3736 text / 0 data / 840 BSS bytes |
| Large profile object (x86-64) | 3851 text / 0 data / 55504 BSS bytes |
| Smoke integrity/baseline | 14/15 pass |
| Full integrity/baseline | 28/29 pass |
| 100-node grid, lab profile | 493/497 unique, 0 duplicates |
| 500-node overload, lab profile | 4100/125000 unique, 0 duplicates |
| Cold churn | 1488/1797 unique, 1 duplicate, FAIL |
| Retained-RAM churn | 1470/1797 unique, 0 duplicates |
| 24h virtual time, lab profile | 861857/863713 unique, 0 duplicates, 0 invalid, 1856 not delivered |

The full matrix count is derived from the completed job's 29 per-case records. Its overall CI result is failure. Passing integrity does not imply acceptable delivery performance. The virtual endurance case took about 802 seconds of wall time, not 24 hours. Object sizes exclude stack, caller buffers and target Radio.

## Known limitations and permitted use

Use only in isolated, authorized test environments such as NULL/LocalLink. No autonomous public forwarding or discovery, RF deployment, safety-critical control, production command execution or OTA. No guarantees of delivery, ordering, exactly-once behavior, confidentiality, authentication or persistent replay protection. Cold restart may produce duplicates; retained-RAM restart is not power-loss persistence. Overload and finite receive queues can lose most offered messages. Reachability is bounded by topology and hop limit. Actual physical-target RAM, stack, transport interoperability, regulatory acceptance, and 24h wall-clock endurance remain unqualified. Public source visibility does not itself grant a software license; no license terms are added by this milestone.

## Reproduce

    sh test/rc3.sh
    python3 test/lab/suite.py --profile smoke --output results-preview-smoke
    python3 test/lab/suite.py --profile full --output results-preview-full --timeout 3600

Do not disable the failed integrity gate. Preserve the historical evidence. No core, test thresholds, wire contract, or public transmission settings were changed for this source preview.
