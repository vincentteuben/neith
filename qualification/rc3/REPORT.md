# NEITH RC3 qualification — release decision HOLD

12 December 2026. Candidate 6b8515b991e23a0b7f0698bd5c22214e3e0d177c. Evidence from [RC3 CI run 49011955183](https://github.com/vincentteuben/neith/actions/runs/49011955183); [RC2 full run 49009696177](https://github.com/vincentteuben/neith/actions/runs/49009696177). This is an evidence-based simulated release review, not a human signature. The full RC3 matrix is in progress at collection.

- Independent oracle: 40/40 scenarios passed with ASan/UBSan, four lab tests passed, small profile smoke passed.
- Nine isolated unicast/broadcast controls passed. Short paced smoke passed.
- Small x86-64 freestanding object: 3736 text / 0 data / 840 BSS bytes. Large: 3851 text / 0 data / 55504 BSS bytes. Both have only radio_tx and radio_rx undefined. The 840 bytes excludes stack, caller buffers and target Radio; AVR RAM not measured.
- Smoke suite: 14/15 pass the previously defined integrity gates. Original cold churn still fails (1 duplicate). New retained-RAM churn passes the integrity gate (0 duplicates, 1470/1797 delivered in the measured scenario); this is not cold-power-loss persistence.
- No invalid application deliveries observed in the smoke cases.
- Last-hop hints reduce transmissions in the measured star and several grid/mesh workloads; the partition case delivers slightly fewer unique packets. This is not a full routing protocol. An asymmetric/stale hint can lose a message; periodic fallback does not retry it.

| Scenario | Offered | RC2 unique | RC3 unique | RC2 duplicate | RC3 duplicate | RC2 TX frames | RC3 TX frames |
|---|---:|---:|---:|---:|---:|---:|---:|
| baseline | 22 | 22 | 22 | 0 | 0 | 24 | 24 |
| baseline-repeat | 22 | 22 | 22 | 0 | 0 | 24 | 24 |
| grid-10 | 52 | 52 | 52 | 0 | 0 | 478 | 354 |
| grid-100 | 497 | 493 | 493 | 0 | 0 | 48932 | 48041 |
| load-1 | 497 | 497 | 497 | 0 | 0 | 49303 | 47735 |
| load-10 | 5000 | 2536 | 2568 | 0 | 0 | 237721 | 231349 |
| line | 497 | 123 | 123 | 0 | 0 | 13278 | 13224 |
| ring | 497 | 139 | 139 | 0 | 0 | 14508 | 14418 |
| star | 497 | 252 | 305 | 0 | 0 | 24901 | 5647 |
| partition | 1801 | 1369 | 1353 | 0 | 0 | 132611 | 127016 |
| churn | 1797 | 1475 | 1488 | 3 | 1 | 142402 | 137433 |
| loss-delay | 404 | 404 | 404 | 0 | 0 | 39838 | 38598 |

RC2 full matrix had 27/28 integrity passes, 861835/863713 uniquely delivered in 24 virtual hours, zero invalid and duplicate deliveries in that case. These are historical RC2 results, not RC3 results.

Release gate: **HOLD**. The original cold-restart integrity requirement remains failed, full RC3 stress matrix has not yet finished, there is no approved capacity envelope or genuine 24h wall-clock endurance and no independent physical-target qualification. Do not tag 1.0.0 or claim production readiness. No public traffic is authorized.

Files: [smoke JSON](smoke.json), [RC2/RC3 CSV](comparison.csv), [RC2 full historical JSON](../rc2/full.json), [controls](controls.json), [paced](paced.json), [protocol output](protocol.txt). Raw artifacts are linked in CI.
