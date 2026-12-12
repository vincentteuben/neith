// =============================================================================
// Historical release fixture — run with the matching frozen core
// =============================================================================

// Virtual festival: four isolated cores, deterministic clock, no external I/O.
#include "neith.h"
#include <array>
#include <deque>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

namespace {
constexpr unsigned N = 4, CAP = 4096, TICKS = 8640;
std::deque<uint8_t> q[N];
bool links[N][N];
uint32_t rng = 0xdef01234;
struct Stats {
    unsigned sent = 0, accepted = 0, delivered = 0, duplicate = 0, invalid = 0, drops = 0, peak = 0;
    uint64_t tx = 0;
} s;
struct Record {
    unsigned day, src, dst;
    bool delivered;
};
std::vector<Record> records( 1 );

unsigned random_byte() {
    rng ^= rng<<13;
    rng ^= rng>>17;
    rng ^= rng<<5;
    return rng&255;
}

void enqueue( unsigned n, uint8_t b ) {
    if( q[n].size() == CAP ) {
        ++s.drops;
        return;
    }
    q[n].push_back( b );
    if( q[n].size()>s.peak ) s.peak = q[n].size();
}

bool tx( unsigned n, uint8_t b ) {
    ++s.tx;
    for( unsigned j = 0; j<N; ++j ) if( links[n][j] ) enqueue( j, b );
    return true;
}

bool rx( unsigned n, uint8_t& b ) {
    if( q[n].empty() ) return false;
    b = q[n].front();
    q[n].pop_front();
    return true;
}
}
#define DECL(I) bool n##I##_init(uint64_t); void n##I##_update(uint32_t); bool n##I##_unicast(uint64_t,const void*,size_t); bool n##I##_receive(NeithPacket&); bool n##I##_tx(uint8_t b){return tx(I,b);} bool n##I##_rx(uint8_t& b){return rx(I,b);}
DECL( 0 ) DECL( 1 ) DECL( 2 ) DECL( 3 )
namespace {
bool ( *init[N] )( uint64_t ) = {n0_init, n1_init, n2_init, n3_init};
void ( *update[N] )( uint32_t ) = {n0_update, n1_update, n2_update, n3_update};
bool ( *send[N] )( uint64_t, const void*, size_t ) = {n0_unicast, n1_unicast, n2_unicast, n3_unicast};
bool ( *receive[N] )( NeithPacket& ) = {n0_receive, n1_receive, n2_receive, n3_receive};

void topology( bool partition, bool ring ) {
    for( unsigned i = 0; i<N; ++i ) for( unsigned j = 0; j<N; ++j ) links[i][j] = ( i+1 == j || j+1 == i );
    if( partition ) links[1][2] = links[2][1] = false;
    if( ring ) links[0][3] = links[3][0] = true;
}

void offer( unsigned day ) {
    unsigned a = random_byte()%N, b = ( a+1+random_byte()%( N-1 ) )%N;
    uint32_t id = uint32_t( records.size() );
    records.push_back( {day, a, b, false} );
    uint8_t p[6] = {0xd0, 0x51, uint8_t( id>>24 ), uint8_t( id>>16 ), uint8_t( id>>8 ), uint8_t( id )};
    ++s.sent;
    if( send[a]( b+1, p, sizeof p ) ) ++s.accepted;
}

void drain( unsigned n, unsigned day ) {
    NeithPacket p;
    while( receive[n]( p ) ) {
        if( p.length != 6 || p.payload[0] != 0xd0 || p.payload[1] != 0x51 ) {
            ++s.invalid;
            continue;
        }
        uint32_t id = 0;
        for( unsigned i = 2; i<6; ++i ) id = ( id<<8 )|p.payload[i];
        if( !id || id >= records.size() ) {
            ++s.invalid;
            continue;
        }
        auto& r = records[id];
        if( r.src+1 != p.source || r.dst+1 != p.destination || r.dst != n ) {
            ++s.invalid;
            continue;
        }
        if( r.delivered ) ++s.duplicate;
        else {
            r.delivered = true;
            if( r.day == day ) ++s.delivered;
        }
    }
}
}

int main() {
    for( unsigned n = 0; n<N; ++n ) if( !init[n]( n+1 ) ) return 2;
    puts( "day,offered,accepted,delivered,duplicate,invalid,queue_drops,peak_queue,tx_bytes" );
    for( unsigned day = 1; day <= 7; ++day ) {
        s = Stats{};
        for( unsigned t = 0; t<TICKS; ++t ) {
            uint32_t now = ( ( day-1 )*TICKS+t )*10000u;
            topology( ( day == 3 || day == 6 ) && t%60<20, ( day == 2 || day == 6 ) && t%60 >= 20 );
            if( ( day == 5 || day == 6 ) && t%120 == 0 ) init[( t/120 )%N]( ( t/120 )%N+1 );
            if( ( day == 4 || day == 6 ) && t%10 == 0 ) for( unsigned k = 0; k<80; ++k ) enqueue( random_byte()%N, uint8_t( random_byte() ) );
            for( unsigned n = 0; n<N; ++n ) update[n]( now );
            unsigned load = day == 2?4:day == 6?2:( t%6 == 0?1:0 );
            for( unsigned k = 0; k<load; ++k ) offer( day );
            for( unsigned round = 0; round<4; ++round ) for( unsigned n = 0; n<N; ++n ) {
                update[n]( now );
                if( day != 2 || t%3 == 0 ) drain( n, day );
            }
        }
        for( unsigned n = 0; n<N; ++n ) drain( n, day );
        printf( "%u,%u,%u,%u,%u,%u,%u,%u,%llu\n", day, s.sent, s.accepted, s.delivered, s.duplicate, s.invalid, s.drops, s.peak, ( unsigned long long )s.tx );
        if( s.invalid ) return 3;
    }
}
