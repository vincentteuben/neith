# Two-node edge lab

Actual GCC/ASan/UBSan runs on both reconstructed baseline and candidate core, identical output, no reported sanitizer failures:

    slow consumer: 2 accepted, 1 delivered
    fast consumer: 2 accepted, 2 delivered
    reboot: first post-reset accepted message not delivered
    reboot: new message delivered after cache expiry
    partition: first message lost, fresh post-reconnect message delivered

Reproduce: sh defqon/run-edge.sh

The single-slot mailbox has a demonstrated loss mode even with a healthy link. After reinitializing a sender, a new message can be suppressed by an unchanged peer's duplicate cache. Recovery after cache expiry is observed, not an exactly-once or guaranteed-recovery claim. Design session identity and delivery semantics before privileged application usage. No production transport is used.
