// =============================================================================
// Historical release fixture — run with the matching frozen core
// =============================================================================

// White-box local regression: same-tick duplicate-cache replacement.
#include "../src/neith.cpp"
#include <cstdio>

bool radio_tx( uint8_t ) {
    return true;
}

bool radio_rx( uint8_t& ) {
    return false;
}

int main() {
    if( !neith_init( 1 ) ) return 2;
    for( uint32_t id = 1; id <= NEITH_DUPLICATES+2; ++id )
        if( already_seen( 2, id ) ) return 3;
    unsigned retained = 0;
    for( const auto& e:node.recent )
        if( e.address == 2 && e.id >= 3 && e.id <= NEITH_DUPLICATES+2 ) ++retained;
    std::printf( "recent entries retained: %u/%u\n", retained, unsigned( NEITH_DUPLICATES ) );
    return retained == NEITH_DUPLICATES?0:1;
}
