#pragma once

// od_test_types.hpp — Minimal Object Dictionary definition used by acceptance tests.
//
// This is the "user's od/device_od.hpp" as seen from the walking skeleton.
// It exercises the OD DSL with the smallest OD that supports a Heartbeat node:
//   - 0x1000/0: Device Type          (uint32_t, ReadOnly,  0x00020192 = CANopen FD DS301)
//   - 0x1017/0: HeartbeatProducerTime (uint16_t, ReadWrite, 1000ms default)
//   - 0x1018/0: Identity sub0        (uint8_t,  ReadOnly,  4 — number of subs)
//
// CONSTRAINT: This file must compile on both g++ 12 and arm-none-eabi-g++ 12
// with -std=c++20 -ffreestanding -fno-exceptions -fno-rtti without any #ifdef.
// It uses only headers from the calippopen ADR-003 allowlist.

#include <cstdint>

#include <calippopen/core/od/od_entry.hpp>
#include <calippopen/core/od/od_map.hpp>
#include <calippopen/core/od/access_type.hpp>

namespace calippopen::test {

// Minimal walking skeleton OD — enough for a Heartbeat-producing node.
using WalkingSkeletonOd = calippopen::OdMap<
    // 0x1000/0 — Device Type (DS301 generic I/O module)
    calippopen::OdEntry<0x1000, 0, uint32_t,
                        calippopen::AccessType::ReadOnly,
                        uint32_t{0x00020192}>,
    // 0x1017/0 — HeartbeatProducerTime in milliseconds
    calippopen::OdEntry<0x1017, 0, uint16_t,
                        calippopen::AccessType::ReadWrite,
                        uint16_t{1000}>,
    // 0x1018/0 — Identity object, number of sub-entries
    calippopen::OdEntry<0x1018, 0, uint8_t,
                        calippopen::AccessType::ReadOnly,
                        uint8_t{4}>
>;

// Malformed OD with wrong type for 0x1017 (uint32_t instead of uint16_t).
// Used only in compile-time diagnostic tests — not instantiated in normal builds.
// The compiler must reject this when included in a build that also provides
// a type-enforcement static_assert in OdEntry.
//
// To use in a compiler-diagnostic test: write this to a .cpp snippet and
// compile it, asserting that compilation fails with a named error.
//
// NOT instantiated here — just available as a named alias for reference.
// #define CALIPPOPEN_TEST_MALFORMED_OD to include this in diagnostic tests.
#ifdef CALIPPOPEN_TEST_MALFORMED_OD
using MalformedOd = calippopen::OdMap<
    calippopen::OdEntry<0x1017, 0, uint32_t,  // WRONG: should be uint16_t
                        calippopen::AccessType::ReadWrite,
                        uint32_t{1000}>
>;
#endif

// OD with duplicate entry at 0x1017 sub0 — used only in compile-time diagnostic tests.
#ifdef CALIPPOPEN_TEST_DUPLICATE_OD
using DuplicateOd = calippopen::OdMap<
    calippopen::OdEntry<0x1017, 0, uint16_t, calippopen::AccessType::ReadWrite, uint16_t{1000}>,
    calippopen::OdEntry<0x1017, 0, uint16_t, calippopen::AccessType::ReadWrite, uint16_t{500}>
    // WRONG: duplicate index 0x1017/0
>;
#endif

} // namespace calippopen::test
