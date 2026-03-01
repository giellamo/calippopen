// main_mcu.cpp — MCU freestanding compile check for calippopen::core.
//
// Compiled as a static library under arm-none-eabi-g++ freestanding flags
// (-ffreestanding -fno-exceptions -fno-rtti -mcpu=cortex-m4 -mthumb).
//
// Purpose: verifies CI invariant #1 and ADR-003 — that all core headers
// compile cleanly under the MCU toolchain without hosted stdlib.
//
// In step 03-01 this file gains a full Node<OD, Driver> spin loop and
// the CMake target becomes a linked ELF with a linker script.

#include <calippopen/core/can/can_fd_frame.hpp>
#include <calippopen/core/can/driver_error.hpp>
#include <calippopen/core/od/access_type.hpp>

// Compile-time invariants verified at MCU-target compile time.
static_assert(sizeof(calippopen::CanFdFrame::data) == 64u,
              "CAN FD payload must be 64 bytes (ISO 11898-1:2015)");

static_assert(static_cast<unsigned>(calippopen::AccessType::ReadOnly)  == 0u,
              "AccessType::ReadOnly wire value mismatch");
static_assert(static_cast<unsigned>(calippopen::AccessType::ReadWrite) == 1u,
              "AccessType::ReadWrite wire value mismatch");
static_assert(static_cast<unsigned>(calippopen::AccessType::WriteOnly) == 2u,
              "AccessType::WriteOnly wire value mismatch");

// Instantiate types to force the compiler to fully process headers.
// A zero-cost no-op at runtime — optimised away entirely at -Os.
namespace calippopen::mcu_check {
[[maybe_unused]] constexpr CanFdFrame  empty_frame{};
[[maybe_unused]] constexpr DriverError sample_error{"mcu: init failed"};
[[maybe_unused]] constexpr AccessType  rw = AccessType::ReadWrite;
} // namespace calippopen::mcu_check
