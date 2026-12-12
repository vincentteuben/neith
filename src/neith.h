// =============================================================================
//
//              _   _ _____ ___ _____ _   _
//             | \ | | ____|_ _|_   _| | | |
//             |  \| |  _|  | |  | | | |_| |
//             | |\  | |___ | |  | | |  _  |
//             |_| \_|_____|___| |_| |_| |_|
//
// NEITH - Universal Mesh Networking
// Small by design. Not by optimization.
//
//             APP <--> NEITH (NWK) <--> RADIO (MAC)
//
// =============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

#define NEITH_MAX_PAYLOAD 224

struct NeithPacket {
    uint64_t source;
    uint64_t destination;
    uint8_t  length;
    uint8_t  payload[NEITH_MAX_PAYLOAD];
};

bool neith_init( uint64_t address );
void neith_update( uint32_t now_ms );
bool neith_unicast( uint64_t destination, const void* data, size_t length );
bool neith_broadcast( const void* data, size_t length );
bool neith_receive( NeithPacket& packet );

// Optional retained-RAM restart; same address and monotonic clock required.
// Clears RX/inbox and discovery, retains sequence and duplicate windows.
// Does not provide persistence across loss of power.
bool neith_restart( uint64_t address, uint32_t now_ms );
