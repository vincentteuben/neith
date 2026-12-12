# D07 — Frank's fictional technical review

**Decision: experimental branch only. Not public-network-ready. No merge to main.**

## Actual evidence

GCC 14.2.0 Debian x86-64. The container could not clone GitHub; src/neith.cpp was reconstructed locally from the connector's returned source. Whitespace/comment-stripped length and FNV-1a matched the baseline (5177, 2e563a39) and candidate (5340, 28d73942). The locally compiled headers preserve the declarations but are not byte-identical copies. Published soak.cpp, run.sh and cache.cpp match the local Git blob SHA. Repeat on a normal checkout before release.

Run:
    sh defqon/run.sh
    c++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie defqon/cache.cpp -o /tmp/neith-cache
    /tmp/neith-cache

The same-tick white-box cache test retains 6/8 latest entries on the baseline (exit 1), 8/8 on the candidate (exit 0). The candidate rotates ties and selects empty slots before replacement; duplicate lookup remains bounded. Its x86-64 -Os object has 2733 text, 0 data, 800 bss versus baseline 2663/0/800. No increase in measured static RAM on this ABI; not a claim about AVR or peak stack.

Both soak runs: 59,040 offered, 59,040 locally accepted, 31,520 uniquely delivered to the intended app in the same simulated day, 0 observed duplicates, 0 invalid app deliveries, 0 simulated link-queue byte drops, 10,266,081 transmitted adapter bytes including protocol traffic. No ASan/UBSan report during either run. Day 2 deliberately combines bursts and slow consumption, so it does not isolate a single loss cause. Candidate CSV is unchanged; cache improvement is demonstrated by the separate regression, not by soak throughput.

## Requirements discovered (proposals, not accepted spec)

| ID | Requirement / decision | Evidence |
|---|---|---|
| DQ-01 | API acceptance must be distinguished from remote application delivery. | 53.39% overall delivery despite 100% local acceptance. |
| DQ-02 | Define mailbox pressure and app-level feedback policy. | Day 2: 36.36% unique delivery. |
| DQ-03 | Specify availability/recovery behavior under partitions. | Day 3: 75.35% delivery. |
| DQ-04 | Define finite duplicate-cache retention and fair replacement; never promise exactly-once. | Targeted regression 6/8 to 8/8. |
| DQ-05 | Define session identity across reboot; never grant command privileges from CRC/address alone. | Architectural review; coarse reboot workload does not prove security. |
| DQ-06 | Specify forwarding and transport airtime/work budgets before any public deployment. | Controlled flood design; physical effects not tested. |
| DQ-07 | Establish application authentication and authorization boundaries, especially for OTA or commands. | Missing from current contract. |
| DQ-08 | Prove complete target RAM/stack, upstream Radio interoperability and existing acceptance suite on checkout. | Host-only experiment; no AVR evidence. |

## Model limitations

Four nodes, 60,480 ticks, 10 seconds per tick, four additional update rounds per tick; synthetic arrivals, deterministic PRNG on this compiler (argument evaluation order may vary across compilers), local random noise, instantaneous byte transport, no RF collisions or timing fidelity, no real people, no actual public festival, no exhaustive fuzzing, no hostile external traffic, no security certification. No claim of seven days wall-clock execution. Side branches are fictional contribution tracks, not independent contributors. Existing main acceptance suite was not rerun here. Read-only inspection of main plus explicit isolated branch writes only.

The five-function NEITH and two-function Radio contracts remain unchanged. Core remains freestanding. Do not enable live automatic forwarding or privileged commands based on this evidence.
