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

// =============================================================================
// RC4 managed profile. The original interface remains an experimental legacy
// profile. Providers are owned by the caller and must outlive the node.
// =============================================================================
#define NEITH_AUTH_TAG 16
#define NEITH_SECURE_MAX_PAYLOAD 217

// Slot zero stores the local TX high-water mark. Slots 1..N store RX windows.
// Empty records are all zero. The provider must bind records to node address,
// slot, profile and deployment; missing/corrupt established state must fail.
// Writes must be atomic, durable, ordered and non-rollbackable before returning
// true. Serialize fields explicitly on disk; do not persist C++ struct padding.
struct NeithRecord {
    uint64_t source, seen;
    uint32_t newest;
};

struct NeithStorage {
    void* context;
    bool (*load)( void*, uint64_t, size_t, NeithRecord& );
    bool (*save)( void*, uint64_t, size_t, const NeithRecord& );
};

// HMAC-SHA-256 truncated to 16 bytes, over a deployment-specific domain prefix
// and the exact 39-byte wire header followed by application bytes.
// A trusted platform supplies the primitive and key; no default key exists.
// Group membership only: a group member can impersonate another member.
struct NeithAuth {
    void* context;
    bool (*tag)( void*, const uint8_t*, size_t, const uint8_t*, size_t, uint8_t* );
};

struct NeithLimits {
    uint16_t origin_burst, forward_burst;
    uint16_t origin_per_second, forward_per_second;
};

struct NeithStats {
    uint32_t origin_limited, forward_limited, auth_rejected, storage_faults, source_full;
};

// Managed mode requires durable storage and a real authentication provider.
// No plaintext fallback. Single-threaded, non-reentrant, local provisioning.
bool neith_init_managed( uint64_t address, const NeithStorage& storage,
                        const NeithAuth& auth, const NeithLimits& limits );
NeithStats neith_stats();
