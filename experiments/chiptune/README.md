# CHIPTUNE PIRATE RADIO
**Experimental fork of RC4. Not NEITH-compatible on the wire. No release approval.**

A fictional crew's intentionally nonconforming proof of concept, implemented as a real local program. They use the Radio byte API directly in RAW mode; the original NEITH core is linked for a separate legacy control. No public socket, RF, Cybernet, network interface, or remote destination is used. AF_UNIX socketpair creates two private endpoints in the same process, with bounded nonblocking operations. No production core files are modified.

    original square-wave riff -> PCM blocks -> Radio -> socketpair -> player -> WAV
                                            `-> NEITH legacy control -^`

Run on Linux (C++11 compiler):

    sh experiments/chiptune/run.sh

Outputs chiptune-output/raw.wav and chiptune-output/neith.wav. One second of original mono unsigned 8-bit PCM at 8 kHz, virtual 10 ms block cadence, no real-time playback or external music required. The player reconstructs WAV offline, not live audio. The private socket is a reliable byte stream; deterministic faults are injected in the application, not measured network failures.

## Their "protocol"

Fixed 92-byte record, little endian: source u32 (DEADBEEF), destination u32 (FFFFFFFF), sequence u32, 80 PCM bytes. No framing recovery, CRC, authentication, hop limit, routing, retries, discovery, or per-peer admission. The 32-bit broadcast marker is just a label on a point-to-point local socket. In NEITH proper addresses are 64-bit; the control uses neith_broadcast() and checks UINT64_MAX. No mapping or silent compatibility shim.

## Frank's review (simulated)

- **Frank:** A stream is not a mesh. At 100 blocks/s this asks for 100 originated frames/s, ten times the RC4 NULL example budget (10/s). No public ether permission. Do not copy their bypass into main.
- **Jan:** Offered/accepted/delivered need separate counters. The test deliberately omits block 30, repeats block 60 and flips one sample in raw block 75. Expected: 100 accepted records, 99 unique, one duplicate, one missing; RAW has one corrupt block. These are assertions, not measurements until the executable runs.
- **Robert:** Real-time playout is a different contract from eventual delivery. Bounded silence concealment, sequence tracking, deadline loss, latency and backpressure need their own tests. The player currently uses a fixed one-second reconstruction buffer.
- **Kevin:** An address is not an identity. Raw records have no authenticity; this is a closed local fixture, not a deployment. The legacy NEITH control is also unauthenticated. Managed RC4 is not exercised by this experiment.

## Questions for main (not changes to main)

1. Should an application declare a time-to-live/deadline so stale audio can be dropped rather than forwarded?
2. Can we express a bounded application traffic class without undermining the managed origin/forward budgets?
3. Should stream applications use a local playout/jitter buffer and sequence numbers independently of network duplicate suppression?
4. Is a byte-at-a-time contract too costly for bulk audio on a socket target? Measure actual CPU and byte counts first.
5. How do we test sustained overload, restart, source admission and multiple listeners without touching public ether?

Raw nominal rate: 9,200 byte/s (73.6 kbit/s) before transport overhead. Audio alone: 8,000 byte/s. The legacy control prints actual local byte counts including framing and control traffic. No apples-to-apples corruption resistance claim: the raw corruption is injected only in RAW mode. No physical RF performance, jitter, scalable broadcast, or managed-security results are claimed.

**Status:** source experiment only; check workflow logs for executed assertions. No merge to main requested.
