# NEITH RC3 — efficiency candidate

12 December 2026. RC3 changes are separate from archived RC1/RC2 evidence. The Radio contract and v0.1 wire layout remain unchanged. The five original application functions remain source-compatible; optional retained-RAM restart is added.

## Frank: bounded forwarding shortcut

A directly heard destination younger than 2 seconds may be selected as the MAC next hop. The fourth sequence in each group of four still uses ordinary flooding; broadcast and unknown destinations always flood. This is a last-hop optimization, not a complete routing protocol. An asymmetric/stale link can cause loss, and periodic flood does not retransmit a particular failed message. No remote ACK. 16-hop limit unchanged. Compare with the same RC2 workload before claiming improvement.

## Bob: small and laboratory profiles

Default: 8 source windows, 1 receive slot, 4 neighbors, 1024 RX bytes/update. Source windows use a nonzero newest-sequence sentinel instead of padded validity flag. Bounded static storage, no heap. Lab profile: 2048 sources, 16 inbox slots, 128 neighbors and 4096 RX bytes/update. A small profile cannot be claimed to support the large-node workload. See `test/rc3.sh` for actual object sizes and independent oracle. The lab profile is compiled explicitly in the manifest.

## Kevin: restart contract

`neith_restart(address, now_ms)` retains replay windows and transmit sequence if RAM and same monotonic clock are retained. Clears receive queue, decoder and neighbor hints; returns false for another address or backward time. This is **not cold boot persistence**. `neith_init` remains a cold reset and the original churn scenario remains unchanged. The new retained-churn scenario is separately labelled; do not substitute it for cold churn. Reliable cold restart requires durable state/epoch and application delivery atomicity, which the Radio contract cannot supply.

## Jan: release decision

RC3 is a laboratory release candidate, not qualified 1.0.0. Existing matrix and integrity thresholds are retained, plus separately measured retained churn. Loss under overload, reachability, physical transport capacity, persistent cold restart, approved operating envelope, and real 24h endurance remain open. No automatic public traffic or production security approval. No simulated test result is presented as executed evidence.

    sh test/rc3.sh
    python3 test/lab/suite.py --profile full --output results-rc3 --timeout 3600

RC2 evidence remains in [qualification/rc2](qualification/rc2/REPORT.md); RC1 evidence in [test/lab/results](test/lab/results/REPORT.md).
