// =============================================================================
// NEITH RC4 - Universal Mesh Networking
// Small by design. Not by optimization.
// APP <--> NEITH (NWK) <--> RADIO (MAC)
// NULL acceptance only.
// =============================================================================
#include "neith.h"
#include "radio.h"
#ifndef NEITH_NEIGHBORS
#define NEITH_NEIGHBORS 4
#endif
#ifndef NEITH_SOURCES
#define NEITH_SOURCES 8
#endif
#ifndef NEITH_INBOX
#define NEITH_INBOX 1
#endif
#ifndef NEITH_RX_BUDGET
#define NEITH_RX_BUDGET 1024
#endif
static_assert( NEITH_NEIGHBORS > 0 && NEITH_SOURCES > 0 &&
               NEITH_INBOX > 0 && NEITH_RX_BUDGET > 0, "Empty capacity" );

namespace {
constexpr uint64_t broadcast = UINT64_MAX;
constexpr uint8_t delimiter = 0x7e, escape = 0x7d;
constexpr uint8_t hello = 0x10, data = 0x11, max_hops = 16;
constexpr uint32_t retention = 60000;
constexpr size_t mac_header = 17, nwk_header = 22, crc_size = 2;
constexpr size_t max_body = mac_header + 255 + crc_size;
static_assert( nwk_header + NEITH_MAX_PAYLOAD <= 255, "Payload exceeds Radio frame" );

// Neighbor hints are expendable: hearing a sender does not prove a symmetric link.
struct Peer {
    uint64_t address;
    uint32_t time;
    bool valid;
};
// A 64-sequence replay window per source. Never evict a live source
// to admit another: resource exhaustion must not reopen an old window.
struct Stamp {
    uint64_t address, seen;
    uint32_t newest, time;
};
// One bounded, unescaped frame body. Invalid data is ignored until a delimiter.
struct Decoder {
    uint8_t bytes[max_body];
    size_t length;
    bool open, escaped, rejected;
};
// One instance per compiled core. All state is statically allocated.
struct Node {
    uint64_t address;
    uint32_t now, next_hello, sequence;
    bool ready, announced;

    size_t head, count;

    Peer peers[NEITH_NEIGHBORS];
    Stamp recent[NEITH_SOURCES];
    NeithPacket mailbox[NEITH_INBOX];

    Decoder rx;

    bool managed, clock_set;
    NeithStorage storage;
    NeithAuth auth;
    NeithLimits limits;
    NeithStats stats;
    uint32_t origin_credit, forward_credit, credit_time;
};
Node node;

// Saturating counters and fixed-point token buckets (1000 units per frame).
void increment( uint32_t& v ) {
    if( v != UINT32_MAX ) ++v;
}

bool persist( size_t slot, const NeithRecord& record ) {
    if( !node.managed ) return true;
    if( node.storage.save( node.storage.context, node.address, slot, record ) ) return true;
    increment( node.stats.storage_faults );
    node.ready = false;
    node.head = node.count = 0;
    return false;
}

uint32_t refill( uint32_t credit, uint16_t burst, uint16_t rate, uint32_t elapsed ) {
    uint64_t total = uint64_t(credit) + uint64_t(rate) * elapsed;
    uint32_t ceiling = uint32_t(burst) * 1000;
    return total > ceiling ? ceiling : uint32_t(total);
}

bool permit( bool origin ) {
    if( !node.managed ) return true;
    uint32_t& credit = origin ? node.origin_credit : node.forward_credit;
    if( credit < 1000 ) {
        increment( origin ? node.stats.origin_limited : node.stats.forward_limited );
        return false;
    }
    credit -= 1000;
    return true;
}

void write_be( uint8_t*& p, uint64_t value, unsigned count ) {
    while( count ) *p++ = uint8_t(value >> (8 * --count));
}

// =============================================================================
// Radio framing / streaming TX
// =============================================================================
uint16_t checksum( uint16_t crc, uint8_t byte ) {
    crc ^= uint16_t(byte) << 8;
    for( unsigned i = 0; i < 8; ++i ) {
        bool high = (crc & 0x8000) != 0;
        crc = uint16_t(crc << 1);
        if( high ) crc ^= 0x1021;
    }
    return crc;
}

uint64_t read_be( const uint8_t* p, unsigned count ) {
    uint64_t result = 0;
    while( count-- ) result = (result << 8) | *p++;
    return result;
}

// Stream TX without a second frame buffer. CRC covers unescaped body bytes.
struct Encoder {
    uint16_t crc;
    bool good;

    void raw( uint8_t byte ) {
        if( !good ) return;
        if( byte == delimiter || byte == escape ) {
            good = radio_tx( escape );
            byte ^= 0x20;
        }
        if( good ) good = radio_tx( byte );
    }

    void field( uint64_t value, unsigned count ) {
        while( count && good ) {
            uint8_t byte = uint8_t(value >> (8 * --count));
            crc = checksum( crc, byte );
            raw( byte );
        }
    }
};

//   Radio header          NEITH header                       Body
//   +--------+--------+---+------+------+--------+--------+-----+-------+-----+
//   | MAC src| MAC dst|len| kind | hops | NW src | NW dst | seq | data  | CRC |
//   +--------+--------+---+------+------+--------+--------+-----+-------+-----+
//      8 B      8 B    1 B  1 B    1 B     8 B      8 B    4 B   0..224  2 B
// MAC addresses describe this link; NW addresses survive forwarding.
// A true return is local byte acceptance, not remote delivery.
bool send_frame( uint8_t kind, uint8_t hops, uint64_t source,
                 uint64_t destination, uint32_t id, const uint8_t* bytes, size_t count,
                 uint64_t link = broadcast ) {
    // Managed frames use distinct type values and authenticate the complete
    // link and network headers, including the mutable hop budget.
    if( !node.ready ) return false;
    uint8_t header[mac_header + nwk_header], tag[NEITH_AUTH_TAG];
    uint8_t* p = header;
    write_be( p, node.address, 8 );
    write_be( p, link, 8 );
    write_be( p, nwk_header + count + (node.managed ? NEITH_AUTH_TAG : 0), 1 );
    write_be( p, node.managed ? (kind | 0x80) : kind, 1 );
    write_be( p, hops, 1 );
    write_be( p, source, 8 );
    write_be( p, destination, 8 );
    write_be( p, id, 4 );

    if( node.managed && !node.auth.tag( node.auth.context, header, sizeof(header), bytes, count, tag ) ) {
        increment( node.stats.auth_rejected );
        return false;
    }

    Encoder tx = { 0xffff, radio_tx( delimiter ) };
    for( uint8_t byte : header ) tx.field( byte, 1 );
    for( size_t i = 0; i < count && tx.good; ++i ) tx.field( bytes[i], 1 );
    if( node.managed )
        for( uint8_t byte : tag ) tx.field( byte, 1 );

    tx.raw( uint8_t(tx.crc >> 8) );
    tx.raw( uint8_t(tx.crc) );
    return tx.good && radio_tx( delimiter );
}

// =============================================================================
// Bounded neighbor and duplicate state
// =============================================================================
void expire() {
    for( auto& p : node.peers )
        if( p.valid && node.now - p.time >= retention ) p.valid = false;
}

// Refresh an existing peer or replace an invalid/oldest entry.
void hear( uint64_t address ) {
    size_t choice = 0;
    for( size_t i = 0; i < NEITH_NEIGHBORS; ++i ) {
        Peer& p = node.peers[i];
        if( p.valid && p.address == address ) {
            p.time = node.now;
            return;
        }
        const Peer& old = node.peers[choice];
        if( old.valid && (!p.valid || node.now - p.time > node.now - old.time) )
            choice = i;
    }
    node.peers[choice] = { address, node.now, true };
}

// A fresh directly heard destination is a last-hop shortcut. Periodically
// retain ordinary flooding so a stale/asymmetric hint is not permanent.
uint64_t next_link( uint64_t destination, uint32_t id, uint64_t previous ) {
    if( destination == broadcast || destination == previous || (id & 3u) == 0 )
        return broadcast;
    for( const auto& p : node.peers )
        if( p.valid && p.address == destination && node.now - p.time < 2000 )
            return destination;
    return broadcast;
}

size_t source_index( uint64_t source ) {
    // Fold the complete EUID into a bounded table index.
    uint32_t key = uint32_t(source) ^ uint32_t(source >> 32);
    key ^= key >> 16;
    key *= 0x7feb352du;
    key ^= key >> 15;
    return key % NEITH_SOURCES;
}

bool live( const Stamp& s ) {
    return s.newest && (node.managed || node.now - s.time < retention);
}

// Modular 32-bit sequence arithmetic: bit zero is the newest sequence.
//
//      older                         newest
//      bit 63 ........ bit 2 bit 1 bit 0
//          +----- 64-sequence window ------+
//
// Expired slots are tombstones; never-used slots terminate the probe.
// A full live-source table rejects new sources rather than evicting live state.
bool already_seen( uint64_t source, uint32_t id ) {
    size_t index = source_index( source );
    size_t choice = NEITH_SOURCES;
    for( size_t offset = 0; offset < NEITH_SOURCES; ++offset ) {
        Stamp& s = node.recent[index];
        if( live(s) && s.address == source ) {
            Stamp next = s;
            uint32_t forward = id - s.newest;
            if( !forward ) return true;
            // Managed sequences never wrap. Legacy mode keeps modular arithmetic.
            if( node.managed ? id > s.newest : forward < 0x80000000u ) {
                next.seen = forward >= 64 ? uint64_t(1) : (s.seen << forward) | 1;
                next.newest = id;
            } else {
                uint32_t back = s.newest - id;
                if( back >= 64 ) return true;
                uint64_t bit = uint64_t(1) << back;
                if( s.seen & bit ) return true;
                next.seen |= bit;
            }
            next.time = node.now;
            // Commit before any application delivery or forwarding. A crash
            // between these operations may lose a packet, never redeliver it.
            if( !persist( index + 1, { next.address, next.seen, next.newest } ) ) return true;
            s = next;
            return false;
        }
        if( !live(s) && choice == NEITH_SOURCES ) choice = index;
        // Never-used slots terminate a probe; expired slots are tombstones.
        if( !s.newest ) break;
        if( ++index == NEITH_SOURCES ) index = 0;
    }
    if( choice == NEITH_SOURCES ) {
        increment( node.stats.source_full );
        return true;
    }
    if( !persist( choice + 1, { source, 1, id } ) ) return true;
    node.recent[choice] = { source, 1, id, node.now };
    return false;
}

// =============================================================================
// Local delivery / RX decoder
// =============================================================================
// Fixed-size ring inbox. Never overwrite an unread packet.
bool deliver( uint64_t source, uint64_t destination, const uint8_t* bytes, size_t count ) {
    if( node.count == NEITH_INBOX ) return false;
    NeithPacket& packet = node.mailbox[(node.head + node.count) % NEITH_INBOX];
    packet.source = source;
    packet.destination = destination;
    packet.length = uint8_t(count);
    for( size_t i = 0; i < count; ++i ) packet.payload[i] = bytes[i];
    ++node.count;
    return true;
}

// RX pipeline: validate size and CRC, filter addresses, handle HELLO,
// suppress duplicates, deliver locally and/or forward. CRC is not authentication.
void accept_frame( const uint8_t* b, size_t n ) {
    size_t overhead = nwk_header + (node.managed ? NEITH_AUTH_TAG : 0);
    size_t maximum = node.managed ? NEITH_SECURE_MAX_PAYLOAD : NEITH_MAX_PAYLOAD;
    if( !node.ready || n < mac_header + overhead + crc_size ||
        n != size_t(b[16]) + mac_header + crc_size ||
        b[16] < overhead || b[16] > overhead + maximum ) return;

    uint16_t crc = 0xffff;
    for( size_t i = 0; i < n - 2; ++i ) crc = checksum( crc, b[i] );
    if( crc != read_be(b + n - 2, 2) ) return;

    uint64_t previous = read_be( b, 8 );
    uint64_t link = read_be( b + 8, 8 );
    uint64_t source = read_be( b + 19, 8 );
    uint64_t destination = read_be( b + 27, 8 );
    uint32_t id = uint32_t(read_be(b + 35, 4));
    uint8_t kind = b[17], hops = b[18];
    size_t count = b[16] - overhead;

    if( node.managed ) {
        if( kind != (hello | 0x80) && kind != (data | 0x80) ) {
            increment( node.stats.auth_rejected );
            return;
        }
        // Authenticate before touching any neighbor, replay or application state.
        uint8_t expected[NEITH_AUTH_TAG];
        const uint8_t* payload = b + mac_header + nwk_header;
        if( !node.auth.tag( node.auth.context, b, mac_header + nwk_header,
                            payload, count, expected ) ) {
            increment( node.stats.auth_rejected );
            return;
        }
        uint8_t difference = 0;
        for( size_t i = 0; i < sizeof(expected); ++i )
            difference |= expected[i] ^ payload[count + i];
        if( difference ) {
            increment( node.stats.auth_rejected );
            return;
        }
        kind &= 0x7f;
    }

    if( previous == broadcast || previous == node.address || source == broadcast ||
        (link != broadcast && link != node.address) || !hops || hops > max_hops ) return;

    if( kind == hello ) {
        if( hops == 1 && source == previous && destination == broadcast && !id && !count )
            hear( previous );
        return;
    }

    if( kind != data || !id || source == node.address ) return;
    hear( previous );
    if( already_seen(source, id) ) return;

    if( destination == node.address || destination == broadcast )
        deliver( source, destination, b + mac_header + nwk_header, count );

    if( destination != node.address && hops > 1 && permit(false) ) {
        uint64_t link_hint = next_link( destination, id, previous );
        send_frame( data, uint8_t(hops - 1), source, destination, id,
                    b + mac_header + nwk_header, count, link_hint );
    }
}

//   delimiter -> collect -> escape -> collect -> delimiter -> validate
//                     |                     |
//                     +-- invalid/overflow -+--> reject until delimiter
// A delimiter closes one frame and opens the next.
void decode( uint8_t byte ) {
    Decoder& d = node.rx;
    if( byte == delimiter ) {
        if( d.open && !d.escaped && !d.rejected && d.length )
            accept_frame( d.bytes, d.length );
        d.length = 0;
        d.open = true;
        d.escaped = d.rejected = false;
        return;
    }

    if( !d.open || d.rejected ) return;
    if( d.escaped ) {
        d.escaped = false;
        if( byte != (delimiter ^ 0x20) && byte != (escape ^ 0x20) ) {
            d.rejected = true;
            return;
        }
        byte ^= 0x20;
    } else if( byte == escape ) {
        d.escaped = true;
        return;
    }

    if( d.length == sizeof(d.bytes) ) {
        d.rejected = true;
        return;
    }
    d.bytes[d.length++] = byte;
}

// Self-unicast bypasses Radio. Sequence zero is reserved for HELLO.
// Failed transmission consumes its sequence; there is no automatic retry.
bool transmit( uint64_t destination, const void* payload, size_t count ) {
    size_t maximum = node.managed ? NEITH_SECURE_MAX_PAYLOAD : NEITH_MAX_PAYLOAD;
    if( !node.ready || count > maximum || (count && !payload) ) return false;
    const uint8_t* bytes = static_cast<const uint8_t*>(payload);
    if( destination == node.address ) return deliver( node.address, destination, bytes, count );
    if( !permit(true) ) return false;
    if( node.managed ) {
        if( node.sequence == UINT32_MAX ) return false;
        uint32_t next = node.sequence + 1;
        if( !persist( 0, { node.address, 0, next } ) ) return false;
        node.sequence = next;
    } else if( ++node.sequence == 0 ) ++node.sequence;
    return send_frame( data, max_hops, node.address, destination, node.sequence,
                       bytes, count, next_link(destination, node.sequence, node.address) );
}
} // namespace

// =============================================================================
// Public interface
// =============================================================================
// Cold initialization loses replay state and the transmit sequence.
// This is the known cold-restart integrity limitation.
bool neith_init( uint64_t address ) {
    if( address == broadcast ) return false;
    node.address = address;
    node.managed = node.clock_set = false;
    node.stats = {};

    node.now = node.next_hello = node.sequence = 0;
    node.head = node.count = 0;
    node.announced = false;

    node.rx.length = 0;
    node.rx.open = node.rx.escaped = node.rx.rejected = false;
    for( auto& p : node.peers ) p.valid = false;
    for( auto& s : node.recent ) s.newest = 0;
    node.ready = true;
    return true;
}

// Managed cold boot reloads both TX and RX state. Never silently fall back.
bool neith_init_managed( uint64_t address, const NeithStorage& storage,
                         const NeithAuth& auth, const NeithLimits& limits ) {
    node.ready = false;
    if( address == broadcast || !storage.load || !storage.save || !auth.tag ||
        !limits.origin_burst || !limits.forward_burst ||
        !limits.origin_per_second || !limits.forward_per_second ) return false;

    if( !neith_init(address) ) return false;
    node.ready = false;
    node.managed = true;
    node.storage = storage;
    node.auth = auth;
    node.limits = limits;
    node.origin_credit = uint32_t(limits.origin_burst) * 1000;
    node.forward_credit = uint32_t(limits.forward_burst) * 1000;

    NeithRecord record{};
    if( !storage.load( storage.context, address, 0, record ) ||
        record.seen || (record.source != address && (record.source || record.newest)) ) {
        increment( node.stats.storage_faults );
        return false;
    }
    node.sequence = record.newest;
    for( size_t i = 0; i < NEITH_SOURCES; ++i ) {
        record = {};
        if( !storage.load( storage.context, address, i + 1, record ) ||
            (!record.newest && (record.source || record.seen)) ||
            (record.newest && (!(record.seen & 1) || record.source == broadcast ||
                               record.source == address)) ) {
            increment( node.stats.storage_faults );
            return false;
        }
        node.recent[i] = { record.source, record.seen, record.newest, 0 };
    }
    // Validate the open-addressing layout: reject duplicate or unreachable slots.
    for( size_t i = 0; i < NEITH_SOURCES; ++i ) {
        if( !node.recent[i].newest ) continue;
        size_t probe = source_index( node.recent[i].address );
        while( probe != i && node.recent[probe].newest &&
               node.recent[probe].address != node.recent[i].address )
            if( ++probe == NEITH_SOURCES ) probe = 0;
        if( probe != i ) {
            increment( node.stats.storage_faults );
            return false;
        }
    }
    node.ready = true;
    return true;
}

NeithStats neith_stats() {
    return node.stats;
}

// In-place restart with retained RAM and the same monotonic clock.
// A power loss is a cold init, not a retained restart.
bool neith_restart( uint64_t address, uint32_t now_ms ) {
    if( !node.ready || node.address != address ||
        uint32_t(now_ms - node.now) >= 0x80000000u ) return false;
    node.now = now_ms;
    node.next_hello = now_ms;
    node.announced = false;
    node.head = node.count = 0;
    node.rx.length = 0;
    node.rx.open = node.rx.escaped = node.rx.rejected = false;
    for( auto& p : node.peers ) p.valid = false;
    return true;
}

// Caller supplies a wrapping monotonic millisecond clock. Announce first,
// then consume a bounded number of bytes; stop at inbox backpressure.
void neith_update( uint32_t now_ms ) {
    if( !node.ready ) return;
    if( node.managed ) {
        if( node.clock_set ) {
            uint32_t elapsed = now_ms - node.credit_time;
            if( elapsed >= 0x80000000u ) return;
            node.origin_credit = refill( node.origin_credit, node.limits.origin_burst,
                                         node.limits.origin_per_second, elapsed );
            node.forward_credit = refill( node.forward_credit, node.limits.forward_burst,
                                          node.limits.forward_per_second, elapsed );
        }
        node.credit_time = now_ms;
        node.clock_set = true;
    }
    node.now = now_ms;
    expire();

    if( !node.announced || uint32_t(now_ms - node.next_hello) < 0x80000000u ) {
        send_frame( hello, 1, node.address, broadcast, 0, nullptr, 0 );
        node.next_hello = now_ms + 30000 + (node.announced ? 0 : uint32_t(node.address % 1000));
        node.announced = true;
    }
    uint8_t byte;
    for( unsigned i = 0; i < NEITH_RX_BUDGET && node.ready && node.count < NEITH_INBOX && radio_rx(byte); ++i )
        decode( byte );
}

bool neith_unicast( uint64_t destination, const void* payload, size_t count ) {
    return destination != broadcast && transmit( destination, payload, count );
}

bool neith_broadcast( const void* payload, size_t count ) {
    return transmit( broadcast, payload, count );
}

// Copy only meaningful bytes. Empty inbox leaves the caller packet unchanged.
bool neith_receive( NeithPacket& packet ) {
    if( !node.ready || !node.count ) return false;
    const NeithPacket& first = node.mailbox[node.head];
    packet.source = first.source;
    packet.destination = first.destination;
    packet.length = first.length;
    for( size_t i = 0; i < packet.length; ++i ) packet.payload[i] = first.payload[i];
    node.head = (node.head + 1) % NEITH_INBOX;
    --node.count;
    return true;
}
