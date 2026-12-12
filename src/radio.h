// =============================================================================
//
// |              ____      _    ____ ___ ___                        |
// |             |  _ \    / \  |  _ \_ _/ _ \                       |
// |             | |_) |  / _ \ | | | | | | |                        |
// |             |  _ <  / ___ \| |_| | | |_| |                      |
// |             |_| \_\/_/   \_\____/___\___/                       |
//
// RADIO - Universal byte interface
//
// Explicit byte transmission and reception through a target adapter.
//
//   +---------+      +---------+      +---------+
//   | Station | <--> |  Radio  | <--> | Target  |
//   +---------+      +---------+      +---------+
//
// =============================================================================

#pragma once
#include <stdint.h>

// Explicit, single-byte operations. False means no byte received or no
// confirmed transmission. On false, radio_rx leaves byte unchanged.
bool radio_tx( uint8_t byte );
bool radio_rx( uint8_t& byte );
