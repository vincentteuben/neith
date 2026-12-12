# NEITH RC2 — laboratory release candidate

RC2 development decision, 12 December 2026. RC1 failed the system qualification; its immutable commit and [measurements](test/lab/results/REPORT.md) remain available. No production/public-network approval.

## Changes

- Fixed-capacity per-source sequence window: 2048 source slots, 64 sequence positions each. Old/out-of-window sequences are rejected while the source entry remains live. Live entries are never evicted to admit new sources; a full table fails closed. Source activity expires after 60 seconds of no newly accepted sequence. Expired entries may be reused. Modular sequence arithmetic handles wrap; half-range ambiguous values are rejected.
- 16-packet FIFO receive queue with backpressure: stop consuming Radio bytes while the queue is full; caller must drain frequently. Up to 4096 RX bytes per update. No dynamic allocation.
- Five-function public interface, Radio contract, frame format, HELLO and 16-hop bound unchanged. No promise of end-to-end delivery. Flooding remains; no routing redesign or retry protocol.
- Source capacity, mailbox and receive-work budget compile-time configurable (`NEITH_SOURCES`, `NEITH_INBOX`, `NEITH_RX_BUDGET`). The default large-node profile trades RAM for integrity; it is not the previous approximately 1 KiB target. No AVR acceptance claimed.

## Acceptance

    sh test/rc2.sh
    python3 test/lab/suite.py --profile smoke --output results-rc2-smoke
    python3 test/lab/suite.py --profile full --output results-rc2-full --timeout 3600

The RC2 oracle is a separate file so historical RC1 expectations remain traceable. For RC1 scripts and exact frozen lab, check out commit 4af6b9bcd0583d39fdbe19d4097f56db470f0a72 first. RC2 qualification uses the same workload configuration and measurement definitions as RC1. Do not equate zero duplicates in a test with an unbounded exactly-once guarantee.

## Open

Cold reboot resets volatile state, and sequence reuse/session ambiguity remains. Resolving this requires a persistent sequence/epoch contract or a versioned session protocol and target support. A finite source window can reject legitimate extremely late data or drop new sources at capacity, and expired state can allow replay; no authentication is implied. Hop-limit unreachable pairs and link/queue capacity still limit goodput. Full qualification, physical transport evidence, capacity SLA, upstream Radio interoperability and true 24-hour endurance remain release gates. Identity is still optional host reference only. No public traffic or automatic OTA authorized.

RC2 source candidate, not NEITH 1.0.0. The CI run is authoritative for measured results.
