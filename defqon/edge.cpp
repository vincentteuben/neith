// =============================================================================
// Historical release fixture — run with the matching frozen core
// =============================================================================

// Two-node NULL lab: distinguish application backpressure from reboot recovery.
#include "neith.h"
#include <deque>
#include <cstdio>
#include <cassert>
static std::deque<uint8_t> q[2];
static bool connected = true;

static bool tx( unsigned i, uint8_t b ) {
    if( connected ) q[1-i].push_back( b );
    return true;
}

static bool rx( unsigned i, uint8_t& b ) {
    if( q[i].empty() ) return false;
    b = q[i].front();
    q[i].pop_front();
    return true;
}
#define DECL(I) bool n##I##_init(uint64_t); void n##I##_update(uint32_t); bool n##I##_unicast(uint64_t,const void*,size_t); bool n##I##_receive(NeithPacket&); bool n##I##_tx(uint8_t b){return tx(I,b);} bool n##I##_rx(uint8_t& b){return rx(I,b);}
DECL( 0 ) DECL( 1 )

static void pump( uint32_t t ) {
    for( unsigned i = 0; i<4; ++i ) {
        n0_update( t );
        n1_update( t );
    }
    assert( q[0].empty() && q[1].empty() );
}

static void reset() {
    q[0].clear();
    q[1].clear();
    connected = true;
    assert( n0_init( 1 ) && n1_init( 2 ) );
    pump( 0 );
}

int main() {
    NeithPacket p{};
    uint8_t a = 42, b = 43;
    reset();
    assert( n0_unicast( 2, &a, 1 ) && n0_unicast( 2, &b, 1 ) );
    pump( 1 );
    assert( n1_receive( p ) && p.payload[0] == a );
    assert( !n1_receive( p ) );
    puts( "slow consumer: 2 accepted, 1 delivered" );
    reset();
    assert( n0_unicast( 2, &a, 1 ) );
    pump( 1 );
    assert( n1_receive( p ) && p.payload[0] == a );
    assert( n0_unicast( 2, &b, 1 ) );
    pump( 2 );
    assert( n1_receive( p ) && p.payload[0] == b );
    puts( "fast consumer: 2 accepted, 2 delivered" );
    reset();
    assert( n0_unicast( 2, &a, 1 ) );
    pump( 1 );
    assert( n1_receive( p ) && p.payload[0] == a );
    assert( n0_init( 1 ) );
    pump( 2 );
    assert( n0_unicast( 2, &b, 1 ) );
    pump( 3 );
    assert( !n1_receive( p ) );
    puts( "reboot: first post-reset accepted message not delivered" );
    pump( 60002 );
    assert( n0_unicast( 2, &b, 1 ) );
    pump( 60003 );
    assert( n1_receive( p ) && p.payload[0] == b );
    puts( "reboot: new message delivered after cache expiry" );
    reset();
    connected = false;
    assert( n0_unicast( 2, &a, 1 ) );
    pump( 1 );
    assert( !n1_receive( p ) );
    connected = true;
    assert( n0_unicast( 2, &b, 1 ) );
    pump( 2 );
    assert( n1_receive( p ) && p.payload[0] == b );
    puts( "partition: first message lost, fresh post-reconnect message delivered" );
}
