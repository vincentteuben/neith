# RC2 / first measured acceptance
12 December 2026. Candidate commit: 929248b037f3a7a27e0ee959c2b5facdbe4fbab5. Evidence from [GitHub Actions run 49009696177](https://github.com/vincentteuben/neith/actions/runs/49009696177). This snapshot is the completed smoke/protocol/control/paced evidence only. Full-matrix run was still in progress at collection. No simulated measurements.
 
- Protocol oracle: 37 scenarios pass under ASan/UBSan; four laboratory unit tests pass.
- Nine low-load controls pass; the 16-hop boundary remains intentional.
- Paced two-node baseline: 22/22 delivered; 11.000096 s elapsed, zero duplicates or invalid deliveries.
- Default freestanding x86-64 -Os object: 3505 text bytes, 0 data bytes, 69904 BSS bytes. Only radio_tx and radio_rx undefined. This is a substantial increase from RC1 (768 BSS bytes); the original tiny target budget is not met.
- Smoke suite: 13/14 cases meet the integrity/baseline gates; churn fails with 3 repeat deliveries after volatile reinitialization. No invalid deliveries in any smoke case. The replay-window design does not guarantee persistence across reset.

| Case | Offered | RC1 unique | RC2 unique | RC1 duplicates | RC2 duplicates |
|---|---:|---:|---:|---:|---:|
| baseline | 22 | 22 | 22 | 0 | 0 |
| baseline-repeat | 22 | 22 | 22 | 0 | 0 |
| grid-10 | 52 | 51 | 52 | 0 | 0 |
| grid-100 | 497 | 146 | 493 | 850 | 0 |
| load-1 | 497 | 263 | 497 | 1342 | 0 |
| load-10 | 5000 | 663 | 2536 | 1083 | 0 |
| line | 497 | 96 | 123 | 294 | 0 |
| ring | 497 | 101 | 139 | 296 | 0 |
| star | 497 | 109 | 252 | 1093 | 0 |
| partition | 1801 | 297 | 1369 | 1190 | 0 |
| churn | 1797 | 328 | 1475 | 1174 | 3 |
| loss-delay | 404 | 205 | 404 | 1656 | 0 |

RC2 is an improved laboratory candidate, not qualified for 1.0.0. The comparison uses the same workload configuration and seed; changes to forwarding can change the order of modeled losses, so individual dropped frames need not match. Remaining issues: volatile reset loses replay state and reuses sequence numbers, flood traffic still overloads finite transport queues, 16-hop topology reachability limits delivery, and the large-node default RAM profile is incompatible with tiny devices. No cold-restart persistence contract or new routing protocol was added. No continuous 24-hour wall-clock run or real RF acceptance. No tag or published production release.

Evidence: [smoke JSON](smoke.json), [comparison CSV](comparison.csv), [controls](controls.json), [paced](paced.json), [protocol excerpts](protocol.txt). Full results, when available, are in the linked CI run.
