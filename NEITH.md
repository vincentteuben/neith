# NEITH — v0.1 wire and historical RC1 behavior

RC2 retains the wire format but changes cache, receive and work-budget behavior. See [RC2.md](RC2.md) for current behavior; the details below describe historical RC1, not the RC2 defaults.

RC3 keeps the wire layout and adds a last-hop MAC destination hint plus retained-RAM restart. See [RC3.md](RC3.md) for active behavior.

## Contract

The five functions in src/neith.h are the only application API. One node per compiled core instance. Addresses are unsigned 64-bit, all-ones is reserved for broadcast. Zero is allowed for local tests, not proof of an allocated identity. Initialize once before use; init resets volatile state. Supply monotonically advancing milliseconds modulo 2^32 to update; call frequently. RX is bounded to 1024 bytes per update; TX is synchronous with the byte adapter. A true send means local acceptance (all frame bytes accepted or self-unicast placed in the mailbox), never remote delivery. False may leave an incomplete frame; a subsequent delimiter resynchronizes the decoder. No automatic retries. Receive leaves its argument unchanged on false; only length bytes are meaningful. An occupied mailbox drops further local deliveries; forwarding is independent. A broadcast is not echoed to its own application.

## Radio binding

The Radio src/radio.h contract is copied verbatim. This first implementation uses a small streaming TX / bounded RX codec compatible with ordinary Radio v0.2 data frames, rather than importing upstream Mac with its four full pending frames. MAC ACK extensions are not implemented. Independent upstream codec interoperability testing remains open.

Radio body, big endian:

    source EUID (8) | destination EUID (8) | payload length (1)
    | NWK payload (0..255) | CRC16 (2)

0x7e delimiters, 0x7d escaping followed by byte XOR 0x20. CRC-16/CCITT-FALSE (poly 0x1021, init 0xffff, no final XOR, big endian), over header and payload. Invalid lengths, CRC, escapes and addresses are discarded. The decoder recovers at a delimiter. Frames with the ACK extension are rejected by exact length check.

## NWK payload

    offset  bytes  meaning
         0      1  kind/version (0x10 HELLO, 0x11 DATA)
         1      1  remaining hop budget (1..16)
         2      8  original source
        10      8  final destination
        18      4  sequence (big endian)
        22    0..224 application bytes

Maximum NWK payload 246 bytes, fits Radio's 255-byte data payload. HELLO has TTL 1, original source equals MAC source, final destination broadcast, sequence 0, no application bytes. Each node sends HELLO at its first update and approximately every 30 seconds with address-dependent phase offset. HELLO is never forwarded. Valid HELLO or DATA (excluding returning own-source traffic) refreshes the direct MAC sender in a bounded neighbor table. The first HELLO is immediate, the next after 30 seconds plus address modulo 1000 ms, then at 30-second intervals. Frequent update calls with gaps below half the modular clock range are required. Entries expire after 60 seconds; hearing a sender does not establish a symmetric link. Neighbor data is currently bookkeeping only.

DATA has a nonzero sequence, initial TTL 16. The original source and destination remain unchanged during forwarding. Each hop writes its own MAC source and broadcasts at the MAC layer. A node suppresses a recently seen (source, sequence) pair and discards its own returning traffic. Local destination consumes without forwarding; broadcast delivers locally and forwards; other destinations are forwarded with TTL decremented if TTL > 1. This is controlled flood routing, not shortest-path or cached next-hop routing. No global topology or route table. Cache replacement prefers empty entries, then the oldest entry, with a rotating cursor to break same-tick ties. With finite duplicate retention, eviction/expiry can allow repeated delivery; TTL bounds the lifetime in hops, not total traffic. Sequence reuse after reboot may temporarily suppress valid packets. CRC detects accidental errors, not malicious traffic. No privacy or authentication.

This is a deliberately bounded NULL baseline. RREQ/RREP, next-hop caches, route repair, load testing and a transport-specific traffic policy are future work before any live deployment. A public adapter must not silently enable autonomous discovery or forwarding.

## Memory

Default build: 4 neighbors, 8 duplicate entries, one 274-byte decoder body, one NeithPacket inbox, scalar state. TX streams directly from caller or RX buffer. No dynamic allocation. NEITH_NEIGHBORS and NEITH_DUPLICATES are compile-time positive capacities; protocol unchanged. Memory does not depend on global node count. Higher traffic may cause cache eviction and mailbox drops.

Actual RC1 local GCC x86-64 -Os object: 768 bytes .bss, 0 bytes .data, 2765 bytes text. This includes compact Radio framing and excludes target buffers, application-owned receive objects and stack. AVR build, real target peak stack and combined SRAM measurement remain open. No size-at-all-costs tricks.

## Acceptance

test/run.sh compiles the freestanding object and reports undefined symbols. It links four independently compiled node states to an isolated in-process NULL bus with configurable topology. Local assertions exercise 3-hop unicast, 224-byte payload including escaped bytes, destination filtering, cyclic broadcast, duplicate suppression within cache capacity, partition and recovery, corrupt CRC/resync, zero payload, self-unicast mailbox backpressure, failed TX and clock wrap. This is a single-threaded simulation, not physical collision testing, independent Radio interoperability, exhaustive fuzzing, or proof of large-network scalability. No external traffic.

## RC1 acceptance and identity boundary

See [RC1.md](RC1.md) for current evidence and [identity/IDENTITY.md](identity/IDENTITY.md) for the optional application-layer proposal. Identity is not implemented inside the core, does not alter wire version, and does not resolve reboot sequence reuse. No authentication or public forwarding approval is implied.
