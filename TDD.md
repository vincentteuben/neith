# TDD / delivery review

Status: experimental NULL-only candidate; not a public-network release.

## Scope and history

Fictional ten-day workshop inspired by test-first development; not ten wall-clock days, not actual participation or endorsement by Robert C. Martin or fifteen independent engineers. The fifteen review perspectives are contract, wire format, CRC, streaming TX, streaming RX, initialization, mailbox, unicast, broadcast, TTL, discovery, duplicate cache, time arithmetic, integration, and quality/coverage. They are review roles, not Git authors.

The original NEITH.md and the public NEITH/Radio headers are the behavioral specification. The five-function API, two-function Radio contract and wire format remain unchanged. The production implementation was replaced rather than patched in place. The independent black-box oracle and runner were committed before the replacement; the first actual local execution was after the replacement. This is test-first ordering in Git, not a fully witnessed red/green/refactor cycle per feature, and not a formal clean-room isolation process.

## Actual local results (GCC 14.2.0, Debian x86-64)

| Check | Result |
|---|---|
| Protocol scenarios | 33 PASS, including every payload length 0..224 |
| Original four-node NULL suite | 6 printed PASS groups |
| AddressSanitizer / UndefinedBehaviorSanitizer | No reported failure in protocol suite |
| Plain gcov executable lines | 160/161 = 99.38% |
| Plain gcov branches executed | 186/186 = 100% |
| Plain gcov branch outcomes taken | 181/186 = 97.31% |
| Plain gcov calls | 38/38 = 100% |
| ASan/UBSan-instrumented gcov lines | 161/162 = 99.38% |
| ASan/UBSan-instrumented outcomes taken | 209/242 = 86.36% |
| Selected deliberate regressions | 7/7 killed by assertions |
| Freestanding -Os object | text 2765, data 0, bss 768 bytes |
| Undefined symbols in optimized object | only radio_rx and radio_tx |

Compared with the baseline's documented 2663/0/800 bytes, this is +102 text, -32 BSS on this ABI. No claim about total SRAM or other targets.

The test container could not resolve github.com. The locally executed reconstructed core and protocol suite matched their published Git blob SHA exactly (060b19a0c7ac0f5f25de138179b29cc5652748fb and 228a9469b4906f052d2047b82e074d69c9ce961b); Radio header and original NULL test also matched. NEITH header declarations matched the whitespace/comment-stripped connector text (FNV-1a f9e8714a), but its Git blob did not match; the original runner was also reconstructed and did not match its published blob. Re-run all scripts from an actual checkout before release. Coverage was measured from the core only, not the hosted oracle, and is not a security or correctness proof.

## Reproduce

    sh test/tdd.sh
    python3 test/mutation.py

The second command is optional and intentionally compiles broken variants in temporary files. Actual local negative controls changed CRC, hop decrement, duplicate suppression, mailbox overflow, payload bound, RX budget and broadcast destination; all seven compiled and failed assertions. The published mutation runner adds a passing control and disables core dumps.

## Open points

- The uncovered duplicate-cache replacement selection line, sequence rollover branch and other unobserved branch outcomes are not silently called covered.
- Single-slot inbox can lose messages; local TX acceptance is not remote delivery.
- A sender reboot can reuse a sequence within a peer's duplicate-retention window. The protocol explicitly permits this failure; no incompatible session extension was invented.
- Duplicate suppression is finite, not exactly-once; no retransmission, delivery ACK, or authenticated identity.
- HELLO phase choice is address modulo 1000 ms, after the first announcement. Frequent modular-clock updates are assumed.
- Actual upstream Radio interoperability, physical RF, AVR RAM/stack, public transport policy, extensive stress and real threat-model review remain open.
- No external transport, automatic deployment, privileged commands or Cybernet transmissions are part of the exercise. Main and Defqon were not changed.
