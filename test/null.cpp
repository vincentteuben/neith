// =============================================================================
// Historical four-node NULL fixture — matching RC1 core required
// =============================================================================

// NULL: isolated virtual links, no external traffic.
#include "neith.h"
#include <assert.h>
#include <deque>
#include <stdio.h>
#include <vector>

#define NODE(N) \
    bool n##N##_init(uint64_t); void n##N##_update(uint32_t); \
    bool n##N##_unicast(uint64_t,const void*,size_t); \
    bool n##N##_broadcast(const void*,size_t); bool n##N##_receive(NeithPacket&); \
    bool n##N##_tx(uint8_t b) { return tx(N,b); } \
    bool n##N##_rx(uint8_t& b) { return rx(N,b); }
static std::deque<uint8_t> queues[4];
static bool links[4][4];
static bool fail_tx;
static unsigned sent[4];

static bool tx( int i, uint8_t b ) {
    if( fail_tx ) return false;
    ++sent[i];
    for( int j = 0; j<4; ++j ) if( links[i][j] ) queues[j].push_back( b );
    return true;
}

static bool rx( int i, uint8_t& b ) {
    if( queues[i].empty() ) return false;
    b = queues[i].front();
    queues[i].pop_front();
    return true;
}
NODE( 0 ) NODE( 1 ) NODE( 2 ) NODE( 3 )

static void connect( int i, int j, bool on = true ) {
    links[i][j] = links[j][i] = on;
}

static void pump( uint32_t t ) {
    for( int i = 0; i<8; ++i ) {
        n0_update( t );
        n1_update( t );
        n2_update( t );
        n3_update( t );
    }
    for( auto& q:queues ) assert( q.empty() );
}

// =============================================================================
// Four-node integration scenarios / one continuous virtual clock
// =============================================================================

int main() {
    assert( !n0_unicast( 2, nullptr, 0 ) );
    assert( !n0_init( UINT64_MAX ) );
    assert( n0_init( 1 ) && n1_init( 2 ) && n2_init( 3 ) && n3_init( 4 ) );

    //   [0] --- [1] --- [2] --- [3]
    // Initial topology: two relays between source and destination.
    connect( 0, 1 );
    connect( 1, 2 );
    connect( 2, 3 );
    pump( 0 );
    NeithPacket p{};
    assert( !n0_receive( p ) && !n1_receive( p ) && !n2_receive( p ) && !n3_receive( p ) );

    // Maximum application payload, including delimiter and escape bytes.
    uint8_t bytes[224];
    for( size_t i = 0; i<sizeof( bytes ); ++i ) bytes[i] = uint8_t( i );
    assert( !n0_unicast( UINT64_MAX, bytes, 1 ) );
    assert( !n0_unicast( 4, nullptr, 1 ) );
    assert( !n0_broadcast( bytes, 225 ) );
    assert( n0_unicast( 4, bytes, sizeof( bytes ) ) );
    pump( 1 );
    assert( !n0_receive( p ) && !n1_receive( p ) && !n2_receive( p ) );
    assert( n3_receive( p ) && p.source == 1 && p.destination == 4 && p.length == 224 );
    for( size_t i = 0; i<sizeof( bytes ); ++i ) assert( p.payload[i] == bytes[i] );
    assert( !n3_receive( p ) );
    puts( "PASS 3-hop unicast / 224 bytes / escaping / destination only" );

    // Close the ring; duplicate delivery must not occur.
    connect( 0, 3 ); // cycle
    assert( n0_broadcast( bytes, 1 ) );
    pump( 2 );
    assert( !n0_receive( p ) );
    assert( n1_receive( p ) && p.source == 1 && p.destination == UINT64_MAX );
    assert( n2_receive( p ) && n3_receive( p ) );
    assert( !n1_receive( p ) && !n2_receive( p ) && !n3_receive( p ) );
    puts( "PASS cyclic broadcast / duplicate suppression" );

    // Remove the shortcut and middle link, then recover with a fresh message.
    connect( 0, 3, false );
    connect( 1, 2, false );
    assert( n0_unicast( 4, bytes, 1 ) );
    pump( 3 );
    assert( !n3_receive( p ) );
    connect( 1, 2 );
    assert( n0_unicast( 4, bytes, 1 ) );
    pump( 4 );
    assert( n3_receive( p ) );
    puts( "PASS partition / recovery without route state" );
    assert( n0_unicast( 4, bytes, 1 ) );

    // Damage an in-flight byte and verify recovery on the next frame.
    assert( queues[1].size()>5 );
    queues[1][5] ^= 1;
    pump( 5 );
    assert( !n3_receive( p ) );
    assert( n0_unicast( 4, bytes, 0 ) );
    pump( 6 );
    assert( n3_receive( p ) && p.length == 0 );
    puts( "PASS CRC rejection / resync / zero payload" );

    // Self-unicast backpressure and a rejected byte transmission.
    assert( n0_unicast( 1, bytes, 1 ) );
    assert( !n0_unicast( 1, bytes, 1 ) );
    assert( n0_receive( p ) && p.source == 1 );
    fail_tx = true;
    assert( !n0_broadcast( bytes, 1 ) );
    fail_tx = false;
    puts( "PASS local backpressure / TX error" );

    // Cross the unsigned millisecond clock boundary.
    pump( UINT32_MAX-10 );
    pump( 10 );
    assert( n0_unicast( 4, bytes, 1 ) );
    pump( 11 );
    assert( n3_receive( p ) );
    puts( "PASS clock wrap / continued communication" );
}
