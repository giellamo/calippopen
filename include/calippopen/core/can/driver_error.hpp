#pragma once

// driver_error.hpp — CAN driver error value type for calippopen::core.
//
// DriverError carries a diagnostic message as a string_view pointing to a
// string literal. No heap allocation, no std::string, no exceptions.
//
// Constraints:
//   - Freestanding-safe: compiles with -ffreestanding -fno-exceptions -fno-rtti
//   - No preprocessor guards, no dynamic dispatch, no iostream
//   - Only headers from the ADR-003 allowlist: <cstddef>, <string_view>
//
// Usage pattern:
//   std::expected<void, DriverError> open(const char* iface) {
//       if (/* failed */)
//           return std::unexpected{DriverError{"vcan0: interface not found"}};
//       return {};
//   }
//
// The char* passed to the constructor MUST outlive the DriverError instance.
// In practice this means: always pass string literals. Never pass a local char[].

#include <cstddef>
#include <string_view>

namespace calippopen {

class DriverError {
public:
    // Construct a DriverError from a string literal.
    // msg must have static storage duration (i.e., be a string literal).
    explicit constexpr DriverError(const char* msg) noexcept : msg_{msg} {}

    // Returns the diagnostic message as a string_view.
    // The returned view is valid as long as the string literal pointed to by
    // msg_ is alive (which is always the case for string literals).
    [[nodiscard]] constexpr std::string_view message() const noexcept {
        return msg_;
    }

private:
    const char* msg_;
};

} // namespace calippopen
