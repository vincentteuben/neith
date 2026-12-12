// Independent protocol oracle. All bytes stay inside a process.
#include "neith.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <vector>
#include <algorithm>
// =============================================================================
// Independent wire oracle / process-local byte queues
// =============================================================================

using Bytes = std::vector<uint8_t>;
static std::deque<uint8_t> in;
static Bytes out;
static size_t limit = size_t( -1 ), reads = 0;

bool radio_tx( uint8_t b ) {
    if( out.size() >= limit ) return false;
    out.push_back( b );
    return true;
}

bool radio_rx( uint8_t& b ) {
    if( in.empty() ) return false;
    b = in.front();
    in.pop_front();
    ++reads;
    return true;
}
static unsigned cases;
#define TEST(name) do { ++cases; std::puts(name); } while(0)

static void put( Bytes& v, uint64_t x, unsigned n ) {
    while( n ) {
        --n;
        v.push_back( uint8_t( x>>( n*8 ) ) );
    }
}

// =============================================================================
// Reference CRC and framing — independent of production encoder
// =============================================================================

static uint16_t crc( const Bytes& b ) {
    unsigned c = 0xffff;
    for( auto x:b ) for( unsigned mask = 128; mask; mask >>= 1 ) {
        bool bit = bool( c&0x8000 ) != bool( x&mask );
        c = ( c<<1 )&0xffff;
        if( bit ) c ^= 0x1021;
    }
    return uint16_t( c );
}

static Bytes wrap( Bytes b ) {
    put( b, crc( b ), 2 );
    Bytes v{0x7e};
    for( auto x:b ) {
        if( x == 0x7e || x == 0x7d ) {
            v.push_back( 0x7d );
            x ^= 0x20;
        }
        v.push_back( x );
    }
    v.push_back( 0x7e );
    return v;
}
static Bytes frame( uint64_t mac, uint64_t src, uint64_t dst, uint32_t seq,
                   uint8_t ttl = 16, Bytes p = {}, uint8_t kind = 0x11, uint64_t link = UINT64_MAX ) {
    Bytes b;
    put( b, mac, 8 );
    put( b, link, 8 );
    b.push_back( uint8_t( 22+p.size() ) );
    b.push_back( kind );
    b.push_back( ttl );
    put( b, src, 8 );
    put( b, dst, 8 );
    put( b, seq, 4 );
    b.insert( b.end(), p.begin(), p.end() );
    return wrap( b );
}

// =============================================================================
// Fixture: inject bytes, advance time, observe application delivery
// =============================================================================

static void feed( const Bytes& b, uint32_t t = 1 ) {
    in.insert( in.end(), b.begin(), b.end() );
    neith_update( t );
}

static void fresh( uint64_t a = 1 ) {
    in.clear();
    out.clear();
    limit = size_t( -1 );
    assert( neith_init( a ) );
    neith_update( 0 );
    out.clear();
}
static NeithPacket p{};

static void empty() {
    p.length = 219;
    p.source = 123;
    assert( !neith_receive( p ) );
    assert( p.length == 219 && p.source == 123 );
}

// =============================================================================
// Protocol scenarios — preserve ordering and shared fixture state
// =============================================================================

int main() {

    // Lifecycle: no network or application activity before initialization.
    TEST( "uninitialized" );
    assert( !neith_unicast( 2, nullptr, 0 ) );
    assert( !neith_broadcast( nullptr, 0 ) );
    empty();
    neith_update( 0 );
    assert( out.empty() );

    TEST( "reserved address" );
    assert( !neith_init( UINT64_MAX ) );

    TEST( "zero address" );
    fresh( 0 );
    assert( neith_unicast( 0, nullptr, 0 ) );
    assert( neith_receive( p ) && p.source == 0 && p.length == 0 );

    // Compare complete encoded bytes, including CRC and delimiter escaping.
    TEST( "HELLO exact wire" );
    in.clear();
    out.clear();
    assert( neith_init( 1 ) );
    neith_update( 0 );
    assert( out == frame( 1, 1, UINT64_MAX, 0, 1, {}, 0x10 ) );
    out.clear();
    neith_update( 1 );
    assert( out.empty() );

    TEST( "HELLO periodic" );
    neith_update( 31000 );
    assert( out == frame( 1, 1, UINT64_MAX, 0, 1, {}, 0x10 ) );

    TEST( "payload limits" );
    fresh();
    uint8_t b = 0x7e;
    assert( !neith_unicast( UINT64_MAX, &b, 1 ) );
    assert( !neith_unicast( 2, nullptr, 1 ) );
    assert( !neith_broadcast( &b, 225 ) );
    assert( out.empty() );

    TEST( "exact unicast wire" );
    assert( neith_unicast( 2, &b, 1 ) );
    assert( out == frame( 1, 1, 2, 1, 16, {0x7e} ) );

    TEST( "exact broadcast wire" );
    out.clear();
    assert( neith_broadcast( nullptr, 0 ) );
    assert( out == frame( 1, 1, UINT64_MAX, 2 ) );
    empty();

    // Fill the configured inbox and verify backpressure and FIFO order.
    TEST( "self and mailbox" );
    fresh();
    for( unsigned i = 0; i<16; ++i ) {
        uint8_t x = uint8_t( i );
        assert( neith_unicast( 1, &x, 1 ) );
    }
    assert( !neith_unicast( 1, &b, 1 ) );
    assert( out.empty() );
    for( unsigned i = 0; i<16; ++i ) assert( neith_receive( p ) && p.payload[0] == i );
    empty();

    // Exercise the full allowed payload range against the independent oracle.
    TEST( "all byte values and lengths" );
    for( unsigned n = 0; n <= 224; ++n ) {
        fresh();
        Bytes data( n );
        for( unsigned i = 0; i<n; ++i )data[i] = uint8_t( i+n );
        assert( neith_unicast( 2, data.data(), n ) );
        assert( out == frame( 1, 1, 2, 1, 16, data ) );
        feed( frame( 2, 2, 1, 1, 16, data ) );
        assert( neith_receive( p ) && p.length == n && std::equal( data.begin(), data.end(), p.payload ) );
        empty();
    }

    TEST( "direct delivery and duplicate" );
    fresh();
    auto f = frame( 2, 2, 1, 1, 16, {42} );
    feed( f );
    assert( neith_receive( p ) && p.source == 2 && p.destination == 1 && p.payload[0] == 42 );
    assert( out.empty() );
    feed( f );
    empty();

    TEST( "mailbox pressure" );
    fresh();
    for( unsigned i = 1; i <= 20; ++i ) feed( frame( 2, 2, 1, i, 16, {uint8_t( i )} ) );
    for( unsigned i = 1; i <= 16; ++i ) assert( neith_receive( p ) && p.payload[0] == i );
    empty();
    neith_update( 2 );
    for( unsigned i = 17; i <= 20; ++i ) assert( neith_receive( p ) && p.payload[0] == i );
    empty();

    TEST( "broadcast forward" );
    fresh();
    feed( frame( 2, 2, UINT64_MAX, 1, 3, {9} ) );
    assert( neith_receive( p ) && p.payload[0] == 9 );
    assert( out == frame( 1, 2, UINT64_MAX, 1, 2, {9} ) );

    TEST( "transit and exhausted TTL" );
    fresh();
    feed( frame( 2, 3, 4, 1, 2, {9} ) );
    assert( out == frame( 1, 3, 4, 1, 1, {9} ) );
    empty();
    out.clear();
    feed( frame( 2, 3, 4, 2, 1, {9} ) );
    assert( out.empty() );
    empty();

    TEST( "own returning packet" );
    fresh();
    feed( frame( 2, 1, UINT64_MAX, 1 ) );
    assert( out.empty() );
    empty();

    TEST( "invalid NWK fields" );
    for( auto bad:{frame( 2, 2, 1, 0 ), frame( 2, 2, 1, 1, 0 ), frame( 2, 2, 1, 1, 17 ), frame( 2, UINT64_MAX, 1, 1 ), frame( 2, 2, 1, 1, 16, {}, 0x12 )} ) {
        fresh();
        feed( bad );
        empty();
        assert( out.empty() );
    }

    TEST( "HELLO never delivers or forwards" );
    fresh();
    feed( frame( 2, 2, UINT64_MAX, 0, 1, {}, 0x10 ) );
    empty();
    assert( out.empty() );

    // An invalid frame must not poison the subsequent valid frame.
    TEST( "CRC and resync" );
    fresh();
    auto bad = f;
    bad[1] ^= 1;
    feed( bad );
    empty();
    feed( f );
    assert( neith_receive( p ) );

    TEST( "truncated and invalid escape" );
    fresh();
    feed( {0x7e, 0x01, 0x7d, 0x00, 0x7e} );
    empty();
    feed( f );
    assert( neith_receive( p ) );

    TEST( "oversize and recovery" );
    fresh();
    Bytes huge( 400, 0x55 );
    huge.insert( huge.begin(), 0x7e );
    huge.push_back( 0x7e );
    feed( huge );
    empty();
    feed( f );
    assert( neith_receive( p ) );

    TEST( "bounded RX" );
    fresh();
    reads = 0;
    in.insert( in.end(), 4500, 0x55 );
    neith_update( 1 );
    assert( reads == 4096 && in.size() == 404 );
    neith_update( 2 );
    assert( in.empty() );

    // Fail at each byte boundary; the next send uses a fresh sequence.
    TEST( "TX failure at every position" );
    const auto expected = frame( 1, 1, 2, 1, 16, {0x7e} );
    for( size_t i = 0; i<expected.size(); ++i ) {
        fresh();
        limit = i;
        assert( !neith_unicast( 2, &b, 1 ) );
        assert( out.size() == i );
        limit = size_t( -1 );
        out.clear();
        assert( neith_unicast( 2, &b, 1 ) );
        assert( out == frame( 1, 1, 2, 2, 16, {0x7e} ) );
    }

    // Advance beyond the replay bitmap and reject old frames.
    TEST( "source window and late replay" );
    fresh();
    for( unsigned i = 1; i <= 130; ++i ) {
        feed( frame( 2, 2, 1, i ) );
        assert( neith_receive( p ) );
    }
    for( unsigned i = 1; i <= 130; ++i ) {
        feed( frame( 2, 2, 1, i ) );
        empty();
    }

    TEST( "expiry and wrap" );
    fresh();
    neith_update( UINT32_MAX-100 );
    feed( f, UINT32_MAX-99 );
    assert( neith_receive( p ) );
    feed( f, 10 );
    empty();
    feed( f, 60000 );
    assert( neith_receive( p ) );

    TEST( "reboot resets local state" );
    fresh();
    feed( f );
    assert( neith_init( 1 ) );
    empty();
    out.clear();
    feed( f );
    assert( neith_receive( p ) );

    TEST( "peer table replacement" );
    fresh();
    for( unsigned i = 2; i <= 9; ++i ) {
        feed( frame( i, i, UINT64_MAX, 0, 1, {}, 0x10 ), i );
        empty();
    }
    feed( frame( 9, 9, UINT64_MAX, 0, 1, {}, 0x10 ), 10 );
    neith_update( 60010 );

    TEST( "older cache entry wins over newer entry" );
    fresh();
    for( unsigned i = 1; i <= 8; ++i ) {
        feed( frame( 2, 2, 1, i ), i );
        assert( neith_receive( p ) );
    }
    neith_update( 60002 );
    feed( frame( 2, 2, 1, 9 ), 60002 );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, 10 ), 60002 );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, 3 ), 60002 );
    empty();

    TEST( "MAC address filtering" );
    for( auto bad:{frame( UINT64_MAX, 2, 1, 1 ), frame( 1, 2, 1, 1 ), frame( 2, 2, 1, 1, 16, {}, 0x11, 3 )} ) {
        fresh();
        feed( bad );
        empty();
        assert( out.empty() );
    }
    fresh();
    feed( frame( 2, 2, 1, 1, 16, {42}, 0x11, 1 ) );
    assert( neith_receive( p ) );

    TEST( "invalid HELLO fields" );
    for( auto bad:{frame( 2, 2, UINT64_MAX, 0, 2, {}, 0x10 ), frame( 2, 3, UINT64_MAX, 0, 1, {}, 0x10 ), frame( 2, 2, 1, 0, 1, {}, 0x10 ), frame( 2, 2, UINT64_MAX, 1, 1, {}, 0x10 ), frame( 2, 2, UINT64_MAX, 0, 1, {1}, 0x10 )} ) {
        fresh();
        feed( bad );
        empty();
        assert( out.empty() );
    }

    TEST( "length and delimiter recovery" );
    fresh();
    feed( {0x55, 0x7e, 0x01, 0x7e, 0x7d, 0x7e} );
    empty();
    Bytes short_body( 39, 0 );
    short_body[16] = 21;
    feed( wrap( short_body ) );
    empty();
    Bytes long_body( 264, 0 );
    long_body[16] = 247;
    feed( wrap( long_body ) );
    empty();
    Bytes mismatch( 39, 0 );
    mismatch[16] = 23;
    feed( wrap( mismatch ) );
    empty();
    feed( f );
    assert( neith_receive( p ) );

    TEST( "broadcast at final hop" );
    fresh();
    feed( frame( 2, 2, UINT64_MAX, 1, 1, {9} ) );
    assert( neith_receive( p ) && p.payload[0] == 9 );
    assert( out.empty() );

    TEST( "frame split across update calls" );
    fresh();
    for( auto x:f ) feed( {x} );
    assert( neith_receive( p ) && p.payload[0] == 42 );

    TEST( "HELLO deadline across wrap" );
    fresh();
    in.clear();
    out.clear();
    assert( neith_init( 1 ) );
    neith_update( UINT32_MAX-100 );
    assert( out == frame( 1, 1, UINT64_MAX, 0, 1, {}, 0x10 ) );
    out.clear();
    neith_update( 100 );
    assert( out.empty() );
    neith_update( 30000 );
    assert( out == frame( 1, 1, UINT64_MAX, 0, 1, {}, 0x10 ) );

    TEST( "out of order within window" );
    fresh();
    feed( frame( 2, 2, 1, 100 ) );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, 98 ) );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, 98 ) );
    empty();
    feed( frame( 2, 2, 1, 36 ) );
    empty();

    // Sequence zero is reserved; wrapping must still suppress prior messages.
    TEST( "modular sequence wrap" );
    fresh();
    feed( frame( 2, 2, 1, UINT32_MAX ) );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, 1 ) );
    assert( neith_receive( p ) );
    feed( frame( 2, 2, 1, UINT32_MAX ) );
    empty();

    TEST( "independent source windows" );
    fresh();
    for( unsigned i = 2; i <= 1001; ++i ) {
        feed( frame( i, i, 1, 1 ) );
        assert( neith_receive( p ) );
    }
    for( unsigned i = 2; i <= 1001; ++i ) {
        feed( frame( i, i, 1, 1 ) );
        empty();
    }

    // A full live-source table must not evict an active replay window.
    TEST( "source exhaustion fails closed" );
    fresh();
    for( unsigned i = 2; i <= 2049; ++i ) {
        feed( frame( i, i, 1, 1 ) );
        assert( neith_receive( p ) );
    }
    feed( frame( 2050, 2050, 1, 1 ) );
    empty();
    feed( frame( 2, 2, 1, 1 ) );
    empty();
    feed( frame( 2050, 2050, 1, 1 ), 60002 );
    assert( neith_receive( p ) );

    // A directly heard destination is a hint, not proof of a symmetric route.
    TEST( "direct neighbor shortcut" );
    fresh();
    feed( frame( 2, 2, UINT64_MAX, 0, 1, {}, 0x10 ) );
    assert( neith_unicast( 2, &b, 1 ) );
    assert( out == frame( 1, 1, 2, 1, 16, {0x7e}, 0x11, 2 ) );
    out.clear();
    assert( neith_unicast( 2, nullptr, 0 ) );
    assert( neith_unicast( 2, nullptr, 0 ) );
    out.clear();
    assert( neith_unicast( 2, nullptr, 0 ) );
    assert( out == frame( 1, 1, 2, 4 ) );
    out.clear();
    neith_update( 2002 );
    assert( neith_unicast( 2, nullptr, 0 ) );
    assert( out == frame( 1, 1, 2, 5 ) );

    TEST( "last hop shortcut" );
    fresh();
    feed( frame( 4, 4, UINT64_MAX, 0, 1, {}, 0x10 ) );
    feed( frame( 2, 3, 4, 1, 3, {9} ) );
    assert( out == frame( 1, 3, 4, 1, 2, {9}, 0x11, 4 ) );

    // Retained RAM is not power-loss persistence; verify both RX and TX sequence state.
    TEST( "retained restart preserves receive and send windows" );
    fresh();
    feed( f );
    assert( neith_receive( p ) );
    assert( neith_unicast( 2, nullptr, 0 ) );
    out.clear();
    assert( !neith_restart( 3, 2 ) );
    assert( !neith_restart( 1, 0 ) );
    assert( neith_restart( 1, 2 ) );
    neith_update( 2 );
    out.clear();
    feed( f, 3 );
    empty();
    assert( neith_unicast( 2, nullptr, 0 ) );
    assert( out == frame( 1, 1, 2, 2, 16, {}, 0x11, 2 ) );
    std::printf( "PASS %u protocol scenarios\n", cases );
}
