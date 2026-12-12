// =============================================================================
// NEITH - Bounded flood routing / Radio v0.2 data frames
// =============================================================================
#include "neith.h"
#include "radio.h"

#ifndef NEITH_NEIGHBORS
#define NEITH_NEIGHBORS 4
#endif
#ifndef NEITH_DUPLICATES
#define NEITH_DUPLICATES 8
#endif
static_assert( NEITH_NEIGHBORS > 0 && NEITH_DUPLICATES > 0, "Empty cache" );

namespace {
constexpr uint64_t all = UINT64_MAX;
constexpr uint8_t flag = 0x7e, escape = 0x7d;
constexpr uint8_t hello = 0x10, data = 0x11, hops = 16;
constexpr size_t mac_header = 17, nwk_header = 22;
constexpr uint32_t lifetime = 60000, hello_period = 30000;

struct Entry {
    uint64_t address;
    uint32_t sequence;
    uint32_t seen;
};
struct Neighbor {
    uint64_t address;
    uint32_t seen;
    bool active;
};

static Entry duplicates[NEITH_DUPLICATES];
static Neighbor neighbors[NEITH_NEIGHBORS];
static NeithPacket inbox;
static uint8_t body[mac_header + 255 + 2];
static uint64_t own;
static uint32_t clock_ms, sequence, last_hello;
static size_t used, duplicate_cursor;
static bool ready, full, active, escaped, invalid, announced;

uint16_t crc_update( uint16_t crc, uint8_t b ) {
    crc ^= uint16_t( uint16_t( b ) << 8 );
    for( uint8_t i = 0; i < 8; ++i )
        crc = uint16_t( (uint16_t( crc << 1 )) ^ ((crc & 0x8000u) ? 0x1021u : 0u) );
    return crc;
}

uint64_t read_be( const uint8_t* p, uint8_t n ) {
    uint64_t v = 0;
    for( uint8_t i = 0; i < n; ++i ) v = (v << 8) | p[i];
    return v;
}

bool put( uint8_t b ) {
    if( b == flag || b == escape ) return radio_tx( escape ) && radio_tx( b ^ 0x20 );
    return radio_tx( b );
}

struct Writer {
    uint16_t crc = 0xffff;
    bool byte( uint8_t b ) {
        crc = crc_update( crc, b );
        return put( b );
    }
    bool number( uint64_t v, uint8_t n ) {
        while( n ) if( !byte( uint8_t( v >> (8 * --n) ) ) ) return false;
        return true;
    }
};

bool transmit( uint8_t kind, uint8_t ttl, uint64_t source, uint64_t destination,
               uint32_t id, const uint8_t* payload, size_t length ) {
    Writer w;
    if( !radio_tx( flag ) || !w.number( own, 8 ) || !w.number( all, 8 ) ||
        !w.byte( uint8_t( nwk_header + length ) ) || !w.byte( kind ) ||
        !w.byte( ttl ) || !w.number( source, 8 ) || !w.number( destination, 8 ) ||
        !w.number( id, 4 ) ) return false;
    for( size_t i = 0; i < length; ++i ) if( !w.byte( payload[i] ) ) return false;
    return put( uint8_t( w.crc >> 8 ) ) && put( uint8_t( w.crc ) ) && radio_tx( flag );
}

void observe( uint64_t address ) {
    size_t slot = 0;
    for( size_t i = 0; i < NEITH_NEIGHBORS; ++i ) {
        if( neighbors[i].active && neighbors[i].address == address ) { slot = i; break; }
        if( !neighbors[i].active || (neighbors[slot].active &&
            clock_ms - neighbors[i].seen > clock_ms - neighbors[slot].seen) ) slot = i;
    }
    neighbors[slot] = { address, clock_ms, true };
}

bool seen( uint64_t source, uint32_t id ) {
    size_t slot = duplicate_cursor;
    for( size_t offset = 0; offset < NEITH_DUPLICATES; ++offset ) {
        const size_t i = (duplicate_cursor + offset) % NEITH_DUPLICATES;
        const Entry& e = duplicates[i];
        if( e.sequence && e.address == source && e.sequence == id ) return true;
        if( duplicates[slot].sequence && (!e.sequence ||
            clock_ms - e.seen > clock_ms - duplicates[slot].seen) ) slot = i;
    }
    duplicates[slot] = { source, id, clock_ms };
    duplicate_cursor = (slot + 1) % NEITH_DUPLICATES;
    return false;
}

bool deliver( uint64_t source, uint64_t destination, const uint8_t* p, size_t n ) {
    if( full ) return false;
    inbox.source = source;
    inbox.destination = destination;
    inbox.length = uint8_t( n );
    for( size_t i = 0; i < n; ++i ) inbox.payload[i] = p[i];
    full = true;
    return true;
}

void frame() {
    if( used < mac_header + nwk_header + 2 || used != mac_header + size_t( body[16] ) + 2 ) return;
    uint16_t crc = 0xffff;
    for( size_t i = 0; i < used - 2; ++i ) crc = crc_update( crc, body[i] );
    if( crc != read_be( body + used - 2, 2 ) ) return;
    const uint64_t peer = read_be( body, 8 ), target = read_be( body + 8, 8 );
    if( peer == all || peer == own || (target != all && target != own) ) return;
    const uint8_t* p = body + mac_header;
    const uint8_t kind = p[0], ttl = p[1];
    const uint64_t source = read_be( p + 2, 8 ), destination = read_be( p + 10, 8 );
    const uint32_t id = uint32_t( read_be( p + 18, 4 ) );
    const size_t n = body[16] - nwk_header;
    if( source == all || !ttl || ttl > hops || n > NEITH_MAX_PAYLOAD ) return;
    if( kind == hello ) {
        if( ttl == 1 && source == peer && destination == all && !id && !n ) observe( peer );
        return;
    }
    if( kind != data || !id ) return;
    observe( peer );
    if( source == own || seen( source, id ) ) return;
    if( destination == own || destination == all ) deliver( source, destination, p + nwk_header, n );
    if( destination != own && ttl > 1 ) transmit( data, ttl - 1, source, destination, id, p + nwk_header, n );
}

void feed( uint8_t b ) {
    if( b == flag ) {
        if( active && !invalid && !escaped ) frame();
        active = true;
        invalid = escaped = false;
        used = 0;
        return;
    }
    if( !active || invalid ) return;
    if( escaped ) {
        escaped = false;
        if( b != (flag ^ 0x20) && b != (escape ^ 0x20) ) { invalid = true; return; }
        b ^= 0x20;
    } else if( b == escape ) { escaped = true; return; }
    if( used == sizeof( body ) ) { invalid = true; return; }
    body[used++] = b;
}

bool send( uint64_t destination, const void* p, size_t n ) {
    if( !ready || n > NEITH_MAX_PAYLOAD || (n && !p) ) return false;
    const uint8_t* bytes = static_cast<const uint8_t*>( p );
    if( destination == own ) return deliver( own, own, bytes, n );
    if( ++sequence == 0 ) ++sequence;
    return transmit( data, hops, own, destination, sequence, bytes, n );
}
}

// =============================================================================
// Public interface
// =============================================================================
bool neith_init( uint64_t address ) {
    if( address == all ) return false;
    own = address;
    sequence = clock_ms = last_hello = 0;
    used = duplicate_cursor = 0;
    full = active = escaped = invalid = announced = false;
    for( auto& e : duplicates ) e.sequence = 0;
    for( auto& n : neighbors ) n.active = false;
    ready = true;
    return true;
}

void neith_update( uint32_t now_ms ) {
    if( !ready ) return;
    clock_ms = now_ms;
    for( auto& e : duplicates ) if( e.sequence && clock_ms - e.seen >= lifetime ) e.sequence = 0;
    for( auto& n : neighbors ) if( n.active && clock_ms - n.seen >= lifetime ) n.active = false;
    if( !announced || clock_ms - last_hello >= hello_period + uint32_t( own % 1000 ) ) {
        announced = true;
        last_hello = clock_ms;
        transmit( hello, 1, own, all, 0, nullptr, 0 );
    }
    uint8_t b;
    for( size_t i = 0; i < 1024 && radio_rx( b ); ++i ) feed( b );
}

bool neith_unicast( uint64_t destination, const void* data, size_t length ) {
    return destination != all && send( destination, data, length );
}

bool neith_broadcast( const void* data, size_t length ) {
    return send( all, data, length );
}

bool neith_receive( NeithPacket& packet ) {
    if( !ready || !full ) return false;
    packet = inbox;
    full = false;
    return true;
}
