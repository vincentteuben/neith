// =============================================================================
// NEITH / NULL laboratory adapter. Not part of the production stack.
// =============================================================================
#include "neith.h"
#include "radio.h"
#include <deque>
#include <vector>
#include <algorithm>
#include <cstring>
#include <openssl/hmac.h>

namespace {
std::deque<uint8_t> rx;
std::vector<uint8_t> tx;
constexpr size_t tx_cap = 65536;

// Independent simulated persistent medium: kept outside the mesh core.
// It survives lab_init but is not physical NVM or power-failure evidence.
NeithRecord records[2049]{};
uint64_t owner;
bool provisioned, fail_read, fail_write, fail_auth;
bool load( void*, uint64_t address, size_t slot, NeithRecord& record ) {
    if( fail_read || !provisioned || owner != address || slot >= 2049 ) return false;
    record = records[slot];
    return true;
}
bool save( void*, uint64_t address, size_t slot, const NeithRecord& record ) {
    if( fail_write || !provisioned || owner != address || slot >= 2049 ) return false;
    records[slot] = record;
    return true;
}

// PUBLIC laboratory fixture key. Never a deployable credential.
bool tag( void*, const uint8_t* header, size_t h, const uint8_t* data,
          size_t n, uint8_t* result ) {
    if( fail_auth || h != 39 || n > NEITH_SECURE_MAX_PAYLOAD ) return false;
    static const uint8_t domain[] = "NEITH-RC4-NULL";
    uint8_t message[sizeof(domain) + 39 + NEITH_SECURE_MAX_PAYLOAD];
    std::memcpy( message, domain, sizeof(domain) );
    std::memcpy( message + sizeof(domain), header, h );
    if( n ) std::memcpy( message + sizeof(domain) + h, data, n );
    uint8_t key[32]{}, digest[EVP_MAX_MD_SIZE];
    unsigned length = 0;
    if( !HMAC( EVP_sha256(), key, sizeof(key), message, sizeof(domain)+h+n,
               digest, &length ) || length != 32 ) return false;
    std::memcpy( result, digest, NEITH_AUTH_TAG );
    return true;
}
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
    if( !provisioned ) {
        owner = address;
        provisioned = true;
    }
    const NeithStorage storage{ nullptr, load, save };
    const NeithAuth auth{ nullptr, tag };
    const NeithLimits limits{ 8, 32, 10, 64 };
    return neith_init_managed( address, storage, auth, limits );
}

void lab_fault( int read, int write, int auth ) {
    fail_read = read;
    fail_write = write;
    fail_auth = auth;
}
void lab_stats( NeithStats* result ) {
    *result = neith_stats();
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
