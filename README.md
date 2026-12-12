# NEITH RC1 — Universal Mesh Networking

**Small by design. Not by optimization.**

12 December 2026 — release candidate for isolated NULL / LocalLink laboratory use. The five-function NEITH and two-function Radio contracts and v0.1 wire protocol are unchanged.

    APP / HU
        |
    optional IDENTITY experiment (application boundary; not core)
        |
    NEITH (NWK)
        |
    compact Radio v0.2 data-frame binding
        |
    radio_tx / radio_rx
        |
    NULL / LocalLink (isolated)

- [Public contract](src/neith.h)
- [Protocol and architecture](NEITH.md)
- [Radio byte contract](src/radio.h) — vendored unchanged from upstream blob d9a1116035f40e4df6fc6007081b7438aea0c197.
- [RC1 acceptance, traceability and open gates](RC1.md)
- [TDD branch report (historical)](TDD.md)
- [Defqon experiment (historical)](defqon/REVIEW.md)
- [Identity proposal and host reference](identity/IDENTITY.md)

## Run

On Linux with GCC, binutils, Python 3 and a POSIX shell:

    sh test/rc1.sh --core-only

For the additional host-only identity test, install the standard Python cryptography package in your local test environment and run:

    sh test/rc1.sh

No Python or cryptography dependency in the core. C++11, freestanding, no heap, OS calls, libc API, STL, RTTI, exceptions or network dependencies. The target supplies nonblocking ordered RX and serialized TX bytes. Single-threaded, non-reentrant. Host test harnesses alone use hosted containers.

## Release boundary

Controlled flood routing, bounded duplicate/neighbor state, HELLO, multi-hop unicast/broadcast, CRC framing and one receive mailbox. TX acceptance is not remote delivery. No guaranteed delivery, exactly-once semantics, authenticated routing, embedded identity provider, command authorization, OTA, or live transport policy. The identity reference is an experimental host-only application protocol; possession of a key never grants a command privilege.

Default optimized x86-64 core: 768 bytes BSS, 0 data, 2765 text. The approximately 1 KiB complete Radio + NEITH RAM goal is not yet demonstrated on AVR or any physical target.

Do not attach automatic HELLO or forwarding to a public channel. No public traffic is authorized by this release.

Original hello_world.txt is retained.
