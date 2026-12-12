# NEITH — Universal Mesh Networking

**TDD experimental rewrite.** See [TDD delivery review](TDD.md) for measured coverage, limitations and the independent protocol suite. The historical baseline measurements below refer to main. Run `sh test/tdd.sh` and optionally `python3 test/mutation.py`. NULL only; no live deployment.

**Small by design. Not by optimization.**

First local implementation, 12 December 2026. A freestanding C++11 network layer using the Radio byte contract. Target: a complete RADIO + NEITH stack in approximately 1 KiB of RAM, even on an 8-bit Arduino. This is a design target, not a measured AVR acceptance result.

    APP / HU
        |
    NEITH (NWK)
        |
    compact Radio v0.2 data-frame binding
        |
    radio_tx / radio_rx
        |
    NULL / target adapter

- [Public contract](src/neith.h)
- [Protocol and architecture](NEITH.md)
- [Radio byte contract](src/radio.h) — vendored unchanged from upstream blob d9a1116035f40e4df6fc6007081b7438aea0c197.
- [NULL acceptance](test/null.cpp)

## Run

On a Linux host with GCC, binutils and a POSIX shell:

    sh test/run.sh

The core has no heap, OS calls, libc API, STL, RTTI, exceptions or network dependencies. The test harness alone uses hosted C++ containers. Compile and link the core with a target implementing the two Radio functions. A target must supply nonblocking RX, ordered bytes, and appropriate frame serialization; the core is single-threaded and non-reentrant. Compiler runtime helpers may be needed on smaller architectures.

## Milestone

Local flood-routing baseline: HELLO neighbor discovery, multi-hop unicast and broadcast, finite duplicate cache and hop limit, CRC framing, and one receive mailbox. No route request/reply cache, MAC ACK mode, end-to-end acknowledgments, persistent identity, authentication, or congestion control yet. No physical RF or Cybernet traffic. Do not attach this automatic-forwarding/HELLO implementation to a public channel. NULL only for this milestone.

Original hello_world.txt is retained.
