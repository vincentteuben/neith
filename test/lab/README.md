# RC3 NULL laboratory

The active bench pins current RC3-derived readability source hashes and explicitly builds the large profile. Historical workloads remain unchanged; retained-churn is a new distinct scenario. Cold churn is still tested. See [RC3 design](../../RC3.md).

See [source review](../../REVIEW.md) for updated pins. Historical RC1 and RC2 descriptions below refer to their respective frozen commits, not the current defaults.

# NEITH RC2 / NULL laboratory

The active bench pins RC2 source hashes. The historical RC1 bench is available at commit 4af6b9bcd0583d39fdbe19d4097f56db470f0a72; its archived evidence remains in [results/REPORT.md](results/REPORT.md). The same workload matrix, virtual clock, topology, queue sizes and delivery oracle are retained for comparison. Controls and paced smoke remain enabled.

# NEITH / NULL Release Qualification Lab

Jan's release qualification sprint. The team roles are simulated review perspectives. No production source changes. No RF, public Cybernet, sockets or external traffic.

Frozen RC1 commit: `10a185c30d22c9260390a2a6bc12ad25847f370f`. The three source blob IDs are verified before every build. The laboratory compiles a Linux ELF shared library containing the unmodified core plus a test-only Radio adapter, then loads byte-identical copies at distinct paths for isolated static state. SHA-256, compiler and flags are in every result. This is a new laboratory build of the frozen sources, not proof of identity to a previously distributed binary (none was supplied). Host dependencies: Python 3 standard library, GCC, Linux dynamic loader.

## Run

    python3 -m unittest discover -s test/lab -p 'test_*.py'
    python3 test/lab/suite.py --profile smoke --output results-smoke
    python3 test/lab/suite.py --profile full --output results-full --timeout 7200

Example (500 nodes, 5% independent frame loss, random graph, offered 50 msg/s/node):

    python3 test/lab/bench.py --nodes 500 --topology random --loss .05 --delay-ms 20 --tick-ms 10 --rate 50 --ticks 500 --queue 4096 --scenario normal

The full matrix includes startup at 10/50/100/250/500/1000 nodes, line/ring/grid/star/random, throughput sweep, network partition and recovery, churn, bounded queue overload, delay/loss, and a 24h **virtual** low-rate run. It is not a continuous 24h real-time endurance run. Each case has an independent process and bounded records/queues. Results are JSON with latency histogram, delivery, accepted vs delivered, duplicates, corruption/misdelivery, queue loss, TX amplification, phase counts, host CPU/wall/RSS, virtual time and binary manifest. A failed or timed-out case remains a failure, never a pass. Drain tail is counted separately; late in-flight data can remain. Startup counts indicate HELLO traffic, not proof of peer convergence.

## Model / limits

Frame-atomic local links, deterministic seeded workload, at least one tick propagation, symmetric links, full duplex, no bandwidth/airtime limit, collisions, RF or MAC retry emulation. The adapter buffers the real byte interface, not a reimplementation of NEITH. Nodes advance once per tick and drain their real mailbox once per update. A successful TX only means local acceptance. Reboot clears local RX and core state; in-flight frames may arrive afterward. Partition gates links on send and receive. The simulator is not Radio upstream interoperability or physical target evidence. Host process RSS includes the simulator, dynamic loader and libraries; it is not embedded RAM. Virtual throughput is offered-window normalized including deliveries in drain tail, not physical goodput. This version exercises unicast only; broadcast qualification and a separate continuous wall-clock endurance runner remain open. No security or OTA authorization claims.

## Gates

- Source freeze and laboratory oracle must pass.
- Lossless two-node baseline: all offered unique payloads delivered, no remaining data, deterministic counters and identical artifact hash across repeat builds.
- No invalid/misdelivered or duplicate application delivery and no partition violation. Record cap is a failed/incomplete case.
- Loss, throughput and latency beyond the baseline are characterization until Vincent approves product thresholds. No arbitrary service-level targets claimed.
- Release HOLD until approved capacity/recovery thresholds, continuous real-time endurance and target evidence are available. No tag or version bump. If integrity fails, preserve artifact/logs, do not fix core in this sprint.

See `suite.py` for the matrix. Never point this lab at a real transport.

## Qualification evidence

See [results/REPORT.md](results/REPORT.md) for the actual failed RC1 qualification and measured limits. Run `python3 test/lab/controls.py` for low-load unicast/broadcast controls. The main workload remains unicast. Use `--pace` to pace virtual ticks against monotonic wall time; the short CI smoke is not a continuous 24-hour qualification.
