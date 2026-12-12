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

// Application bytes only; Radio/NWK headers are separate.
#define NEITH_MAX_PAYLOAD 224

struct NeithPacket {
    uint64_t source;
    uint64_t destination;
    uint8_t  length;
    uint8_t  payload[NEITH_MAX_PAYLOAD];
};

// Cold start: resets volatile state. The all-ones address is reserved.
bool neith_init( uint64_t address );

// Advance the node using a wrapping monotonic millisecond clock.
void neith_update( uint32_t now_ms );

// True means local acceptance only; no remote acknowledgement.
// A zero-length payload may use nullptr.
bool neith_unicast( uint64_t destination, const void* data, size_t length );
bool neith_broadcast( const void* data, size_t length );

// Pop one packet; false leaves the supplied packet unchanged.
bool neith_receive( NeithPacket& packet );

// Optional retained-RAM restart; same address and monotonic clock required.
// Clears RX/inbox and discovery, retains sequence and duplicate windows.
// Does not provide persistence across loss of power.
bool neith_restart( uint64_t address, uint32_t now_ms );
