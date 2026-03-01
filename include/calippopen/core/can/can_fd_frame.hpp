#pragma once

// can_fd_frame.hpp — CAN FD frame value type for calippopen::core.
//
// CanFdFrame is the fundamental unit of communication in the CAN FD protocol.
// It is a plain aggregate value type: trivially copyable, standard layout,
// no heap, safe for DMA and memcpy.
//
// Design notes:
//   - Uses a raw C array for the payload to remain freestanding-safe with
//     arm-none-eabi-g++ without requiring newlib C++ headers.
//   - uint8_t / uint32_t come from <stdint.h> (available in all freestanding envs).
//   - The compile-time invariants (trivially copyable, standard layout) are
//     verified in tests/unit/core/test_core_types.cpp with g++-14, which has
//     access to <type_traits>.
//
// CAN FD specifics (ISO 11898-1:2015):
//   - id:   29-bit extended or 11-bit standard CAN identifier
//   - dlc:  Data Length Code (0–15; values >8 encode 12, 16, 20, 24, 32, 48, 64 bytes)
//   - brs:  Bit Rate Switch — data phase transmitted at higher bit rate
//   - esi:  Error State Indicator — set if transmitter is error-passive
//   - data: payload, maximum 64 bytes (vs 8 bytes for classic CAN)

#include <stdint.h>  // NOLINT(modernize-deprecated-headers) — C header for freestanding safety

namespace calippopen {

// Maximum CAN FD payload size in bytes (ISO 11898-1:2015).
inline constexpr unsigned kCanFdMaxDataBytes = 64u;

struct CanFdFrame {
    uint32_t id;                      // CAN ID (11-bit or 29-bit)
    uint8_t  dlc;                     // Data Length Code (0–15)
    bool     brs;                     // Bit Rate Switch flag
    bool     esi;                     // Error State Indicator flag
    uint8_t  data[kCanFdMaxDataBytes]; // Payload bytes (up to 64)
};

} // namespace calippopen
