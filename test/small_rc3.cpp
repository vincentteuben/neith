// Default profile acceptance, with no hosted dependencies in the core.
#include "neith.h"
#include <cassert>
#include <cstdio>

bool radio_tx( uint8_t ) {
    return true;
}

bool radio_rx( uint8_t& ) {
    return false;
}

int main() {
    NeithPacket p;
    uint8_t value = 42;
    assert( neith_init( 1 ) );
    neith_update( 0 );
    assert( neith_unicast( 1, &value, 1 ) );
    assert( !neith_unicast( 1, &value, 1 ) );
    assert( neith_receive( p ) && p.length == 1 && p.payload[0] == 42 );
    assert( !neith_receive( p ) );
    assert( neith_restart( 1, 1 ) );
    assert( neith_unicast( 2, &value, 1 ) );
    puts( "PASS small profile" );
}
