# RC1 / Qualification decision: HOLD

12 December 2026. Jan's simulated release review, based on actual GitHub Actions measurements. Frozen production commit remains 10a185c30d22c9260390a2a6bc12ad25847f370f.

Evidence: [completed full qualification run](https://github.com/vincentteuben/neith/actions/runs/49006175886/job/150734186499). All 28 parsed case rows retained in [full-run.json](full-run.json) and selected columns in [full-run.csv](full-run.csv). Full and smoke jobs failed integrity gates; the first earlier run had build failures, not product measurements. Artifact SHA-256 from the measured run: `071f440f50111fe4c85d5276d3de5440e5a5353e8ff5b27afa561aa08d2b88b5`.

| Finding | Evidence | Disposition |
|---|---|---|
| Baseline | 22/22 delivered twice, identical counters and binary hash | PASS |
| Startup | 1000 HELLO frames for 1000 nodes | PASS for startup only, no discovery convergence claim |
| Application integrity under load | Grid 50: 102/246 unique, 836 repeat deliveries; grid 1000: 214/4934 unique, 790 repeats | FAIL |
| Queue pressure | Grid 1000: 2,338,858 dropped link-frame copies | FAIL for tested workload |
| Overload | 500 random nodes, 125000 offered, 1209 unique delivered | Characterized; no capacity SLA approved |
| Virtual endurance | 24h virtual, 863713 offered, 199695 unique, 638326 duplicates, 0 invalid | FAIL; not real-time endurance |
| Physical RF / target acceptance | Not performed | OPEN |

The underlying implementation has a bounded recent-message cache, a single-slot mailbox, bounded RX work and a 16-hop forwarding limit. These are plausible contributors; the measurements alone do not prove their relative causal contribution. A large grid also contains source/destination pairs beyond the hop limit. No claim that every loss is congestion. No changes to the production core are allowed in this sprint.

Integrity gate: zero duplicate or invalid deliveries; failed. No release tag, no version bump. The approved operating envelope remains unspecified. Do not equate local TX acceptance with end-to-end delivery. No public traffic or production security approval.

## Additional controls

Added isolated low-load unicast and broadcast tests, including hop boundary and disconnected links, plus paced smoke and a local continuous wall-clock mode. These controls are new evidence only when executed. The disconnected and connected tests are separate fresh networks, not proof of convergence after a live merge. The model still has frame-atomic links and no physical airtime, collisions or upstream Radio interoperability.

A continuous 24h local two-node paced baseline (not a high-load qualification):

    python3 test/lab/bench.py --nodes 2 --topology line --rate 1 --tick-ms 1000 --ticks 86400 --drain-ticks 10 --pace --max-messages 500000 > paced-24h.json

Run in a persistent local environment. A short CI paced smoke does not substitute for this. Monitor RSS externally if memory growth over time is required; the bench reports peak RSS. No 24h real-time run has been completed.

Next release decision requires an explicit product envelope and integrity fixes in a separately authorized RC2, followed by repeat qualification. Preserve all failed cases.
