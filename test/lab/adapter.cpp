// =============================================================================
// NEITH / NULL laboratory adapter. Not part of the production stack.
// =============================================================================
#include "neith.h"
#include "radio.h"
#include <deque>
#include <vector>
#include <algorithm>
#include <cstring>

namespace {
std::deque<uint8_t> rx;
std::vector<uint8_t> tx;
constexpr size_t tx_cap = 65536;
}

bool radio_tx( uint8_t byte ) {
    if( tx.size() == tx_cap ) return false;
    tx.push_back( byte );
    return true;
}

bool radio_rx( uint8_t& byte ) {
    if( rx.empty() ) return false;
    byte = rx.front();
    rx.pop_front();
    return true;
}
extern "C" {

int lab_init( uint64_t address ) {
    rx.clear();
    tx.clear();
    return neith_init( address );
}

int lab_restart( uint64_t address, uint32_t now ) {
    rx.clear();
    tx.clear();
    return neith_restart( address, now );
}

void lab_update( uint32_t now ) {
    neith_update( now );
}

int lab_send( uint64_t dst, const void* p, size_t n ) {
    return dst == UINT64_MAX ? neith_broadcast( p, n ) : neith_unicast( dst, p, n );
}

int lab_receive( NeithPacket* p ) {
    return neith_receive( *p );
}

size_t lab_pending() {
    return rx.size();
}

size_t lab_take( uint8_t* p, size_t cap ) {
    if( tx.size() > cap ) return SIZE_MAX;
    size_t n = tx.size();
    if( n ) std::memcpy( p, tx.data(), n );
    tx.clear();
    return n;
}

int lab_feed( const uint8_t* p, size_t n, size_t cap ) {
    if( rx.size() > cap || n > cap - rx.size() ) return false;
    rx.insert( rx.end(), p, p+n );
    return true;
}
}
