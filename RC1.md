# NEITH RC1 / release acceptance

12 December 2026 — isolated laboratory release candidate, not production/public-network approval.

## Integration decision

TDD protocol-derived core is the implementation base. Defqon's rotating duplicate replacement is already present in TDD; the white-box cache test was ported to the TDD state. Retain all Defqon experiments and side-track findings, TDD oracle and mutation suite, and the identity proposal, reference model and tests. The original workshop reports describe their historical branches, not RC1. The workshops were simulated and the named reviewers are fictional review perspectives, not real contributors or endorsements.

Core style: explicit fixed-width types, no heap, compact state, named framing dimensions, section banners, single public interface and no new dependencies. The wire constants now derive from the public payload bound. The API and wire version are unchanged. No speculative route/ACK/session extensions have been silently merged. Identity remains a separate optional host reference, not an embedded feature.

## Fresh local evidence

GCC 14.2.0 Debian x86-64; Python cryptography 46.0.4. Reconstructed files from connector output because the execution environment cannot resolve github.com. The locally executed RC1 core, headers, protocol oracle, original NULL test, Defqon soak/edge/cache, and identity files were checked by Git blob hash (see below). Individual test commands were run directly; the aggregate shell runner is provided for normal checkout reproduction and was not itself run as a single command here.

| Check | Result |
|---|---|
| Protocol scenarios (ASan/UBSan) | 33 PASS, all payload lengths 0..224 |
| Original four-node NULL suite (ASan/UBSan) | 6 PASS groups |
| Defqon same-tick duplicate cache (ASan/UBSan) | 8/8 retained |
| Defqon edge cases (ASan/UBSan) | 5 expected outcomes, including documented loss |
| Defqon virtual seven-day soak (ASan/UBSan) | completed; 59,040 accepted, 31,520 uniquely delivered in same simulated day |
| Selected deliberate regressions | 7/7 rejected by test assertions |
| Identity host reference | 15/15 PASS |
| Plain core gcov lines | 162/163 (99.39%) |
| Plain core gcov branches executed | 186/186 (100%) |
| Plain core gcov branch outcomes taken | 181/186 (97.31%) |
| Plain core gcov calls | 38/38 (100%) |
| ASan/UBSan core gcov lines | 163/164 (99.39%) |
| Optimized freestanding object | text 2765, data 0, BSS 768 |
| Optimized undefined symbols | radio_rx, radio_tx only |

No sanitizer report in the runs. Not exhaustive fuzzing, security certification, physical RF, independent upstream Radio interoperability or target stack/RAM acceptance.

The new soak output is [defqon/rc1.csv](defqon/rc1.csv). 0 observed duplicate/invalid deliveries and 0 simulated queue byte drops; 11,132,961 adapter TX bytes. Delivered 53.39% of offered traffic in this synthetic workload; 100% local acceptance does NOT mean reliability. TX-byte count differs from the old Defqon core; discovery schedule changed in TDD. No throughput improvement claimed. The single-slot inbox and reboot sequence reuse remain observable loss modes.

## Requirements disposition

| Requirement | RC1 decision |
|---|---|
| DQ-01 local acceptance vs delivery | documented, regression-tested |
| DQ-02 mailbox pressure | one-slot drop behavior retained and tested; delivery feedback future |
| DQ-03 partitions and recovery | fresh delivery after reconnect tested; no retry guarantee |
| DQ-04 duplicate retention | bounded empty/oldest selection, rotating ties; test retained |
| DQ-05 session identity across reboot | limitation reproduced; session protocol still open; key possession is not session deduplication |
| DQ-06 forwarding/work budget | 1024 RX bytes per update and TTL retained; transport airtime/congestion policy open; public use prohibited |
| DQ-07 authentication/authorization | explicit enrolled Ed25519 key-possession experiment, host only; authenticated application messages and permissions open |
| DQ-08 target RAM, interoperability | host object and original NULL suite tested; AVR stack/SRAM and independent upstream Radio interoperability open |

Identity is not an authenticated channel. Never authorize a command or OTA from CRC, address, HELLO, or a previous key-possession proof. No public transmission, no automatic remote deployment. No embedded crypto provider or full identity-over-mesh acceptance yet.

## Reproduce

    sh test/rc1.sh --core-only
    sh test/rc1.sh

Second command requires local Python cryptography. No new runtime dependencies in src.

## Tested Git blobs

    src/neith.cpp        ec1f8204fc1627758deeaad6112cbebf138fee32
    src/neith.h          42cd6f03b6dd57b358a7bb40a2a1620d42a03008
    src/radio.h          d9a1116035f40e4df6fc6007081b7438aea0c197
    test/protocol.cpp    228a9469b4906f052d2047b82e074d69c9ce961b
    test/null.cpp        8132c45f6f689fd2e88228db87a2a1e2bf438275
    test/mutation.py     9220f5b87d0df34a9db0cce2262df6982cf38d9f
    defqon/cache.cpp     8459b891d8e533d8bd9b7f9fe3bb6540d971929d
    defqon/edge.cpp      dcb7da3a564d962c7af22745ca152f2ff887875a
    defqon/soak.cpp      4a8ecf14d1ab24927ddb786b4f659b8b799eefce
    identity/model.py    2cda6f9b33fe69590d852f75b777914ce7db53d7
    identity/test_model.py e89a81c5c1b9195ed57c3a438ed9df617ad505bf
