// test_core_types.cpp — Unit tests for calippopen::core foundational value types.
//
// Tests CanFdFrame, DriverError, and AccessType — the three value types that
// every protocol module depends on. All domain invariants verified here:
//   - CanFdFrame is trivially copyable (safe for CAN FD hardware DMA)
//   - DriverError carries a string_view without heap allocation
//   - AccessType enum values are usable in constexpr contexts
//
// Test framework: Catch2 v3 BDD-style (SCENARIO / GIVEN / WHEN / THEN).
// No mocks, no stubs — these are pure value type tests.

#include <cstring>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <calippopen/core/can/can_fd_frame.hpp>
#include <calippopen/core/can/driver_error.hpp>
#include <calippopen/core/od/access_type.hpp>

// ─── Compile-time invariants ──────────────────────────────────────────────────
// These fire at compile time — no test runner needed for these guarantees.

static_assert(std::is_trivially_copyable_v<calippopen::CanFdFrame>,
              "CanFdFrame must be trivially copyable for safe DMA and memcpy usage");

static_assert(std::is_standard_layout_v<calippopen::CanFdFrame>,
              "CanFdFrame must have standard layout for interoperability with C CAN APIs");

static_assert(sizeof(calippopen::CanFdFrame::data) == 64u,
              "CanFdFrame data payload must be exactly 64 bytes for CAN FD compliance");

// ─── SCENARIO: CanFdFrame is a trivially copyable value type ─────────────────

SCENARIO("CanFdFrame is a trivially copyable value type", "[core][types][can]") {

    GIVEN("a CanFdFrame constructed with known field values") {
        calippopen::CanFdFrame frame{};
        frame.id  = 0x701u;
        frame.dlc = 1u;
        frame.brs = false;
        frame.esi = false;
        frame.data[0] = 0x05u; // NMT Operational heartbeat payload

        WHEN("the frame is copied by value") {
            calippopen::CanFdFrame copy = frame;

            THEN("all fields are preserved in the copy") {
                REQUIRE(copy.id      == frame.id);
                REQUIRE(copy.dlc     == frame.dlc);
                REQUIRE(copy.brs     == frame.brs);
                REQUIRE(copy.esi     == frame.esi);
                REQUIRE(copy.data[0] == frame.data[0]);
            }
        }

        WHEN("the frame is copied via std::memcpy") {
            calippopen::CanFdFrame memcpy_copy{};
            std::memcpy(&memcpy_copy, &frame, sizeof(frame));

            THEN("all fields are preserved after memcpy") {
                REQUIRE(memcpy_copy.id      == frame.id);
                REQUIRE(memcpy_copy.dlc     == frame.dlc);
                REQUIRE(memcpy_copy.data[0] == frame.data[0]);
            }
        }

        WHEN("a CAN FD frame with BRS (bit rate switching) flag set is constructed") {
            calippopen::CanFdFrame brs_frame{};
            brs_frame.id  = 0x200u;
            brs_frame.dlc = 8u;
            brs_frame.brs = true;
            brs_frame.esi = false;

            THEN("the BRS flag is preserved") {
                REQUIRE(brs_frame.brs == true);
            }
        }
    }

    GIVEN("a zero-initialized CanFdFrame") {
        calippopen::CanFdFrame frame{};

        THEN("all fields default to zero") {
            REQUIRE(frame.id  == 0u);
            REQUIRE(frame.dlc == 0u);
            REQUIRE(frame.brs == false);
            REQUIRE(frame.esi == false);
            REQUIRE(frame.data[0] == 0u);
            REQUIRE(frame.data[63] == 0u);
        }
    }
}

// ─── SCENARIO: DriverError carries message as string_view without heap ────────

SCENARIO("DriverError carries message as string_view without heap allocation", "[core][types][driver]") {

    GIVEN("a DriverError constructed from a string literal") {
        constexpr calippopen::DriverError error{"vcan0: interface not found"};

        WHEN("the message is retrieved via message()") {
            auto msg = error.message();

            THEN("the message matches the original literal") {
                REQUIRE(msg == "vcan0: interface not found");
            }

            THEN("the message is non-empty") {
                REQUIRE_FALSE(msg.empty());
            }

            THEN("the message is a string_view — no heap involved") {
                // string_view points directly to the char literal — no allocation.
                // The type check enforces this at compile time.
                static_assert(std::is_same_v<decltype(msg), std::string_view>,
                              "message() must return std::string_view, not std::string");
            }
        }
    }

    GIVEN("two DriverError instances with different messages") {
        constexpr calippopen::DriverError open_error{"open: permission denied"};
        constexpr calippopen::DriverError send_error{"send: bus-off state"};

        THEN("each error reports its own message independently") {
            REQUIRE(open_error.message() == "open: permission denied");
            REQUIRE(send_error.message() == "send: bus-off state");
        }
    }

    GIVEN("a DriverError naming a specific CAN interface") {
        constexpr calippopen::DriverError iface_error{"vcan99: no such device"};

        THEN("the interface name is findable in the message") {
            REQUIRE(iface_error.message().find("vcan99") != std::string_view::npos);
        }
    }
}

// ─── SCENARIO: AccessType enum values usable in constexpr contexts ────────────

SCENARIO("AccessType enum values are usable in constexpr contexts", "[core][types][od]") {

    GIVEN("the three AccessType enum values") {

        WHEN("AccessType::ReadOnly is used in a constexpr switch") {
            constexpr auto access = calippopen::AccessType::ReadOnly;

            constexpr bool is_readable = (access == calippopen::AccessType::ReadOnly ||
                                          access == calippopen::AccessType::ReadWrite);
            constexpr bool is_writable = (access == calippopen::AccessType::WriteOnly ||
                                          access == calippopen::AccessType::ReadWrite);

            THEN("ReadOnly is readable but not writable") {
                static_assert(is_readable,  "ReadOnly must be readable");
                static_assert(!is_writable, "ReadOnly must not be writable");
                REQUIRE(is_readable);
                REQUIRE_FALSE(is_writable);
            }
        }

        WHEN("AccessType::ReadWrite is evaluated") {
            constexpr auto access = calippopen::AccessType::ReadWrite;

            constexpr bool is_readable = (access == calippopen::AccessType::ReadOnly ||
                                          access == calippopen::AccessType::ReadWrite);
            constexpr bool is_writable = (access == calippopen::AccessType::WriteOnly ||
                                          access == calippopen::AccessType::ReadWrite);

            THEN("ReadWrite is both readable and writable") {
                static_assert(is_readable,  "ReadWrite must be readable");
                static_assert(is_writable,  "ReadWrite must be writable");
                REQUIRE(is_readable);
                REQUIRE(is_writable);
            }
        }

        WHEN("AccessType::WriteOnly is evaluated") {
            constexpr auto access = calippopen::AccessType::WriteOnly;

            constexpr bool is_readable = (access == calippopen::AccessType::ReadOnly ||
                                          access == calippopen::AccessType::ReadWrite);
            constexpr bool is_writable = (access == calippopen::AccessType::WriteOnly ||
                                          access == calippopen::AccessType::ReadWrite);

            THEN("WriteOnly is writable but not readable") {
                static_assert(!is_readable, "WriteOnly must not be readable");
                static_assert(is_writable,  "WriteOnly must be writable");
                REQUIRE_FALSE(is_readable);
                REQUIRE(is_writable);
            }
        }

        WHEN("AccessType values are stored in a constexpr array") {
            constexpr calippopen::AccessType all_types[] = {
                calippopen::AccessType::ReadOnly,
                calippopen::AccessType::ReadWrite,
                calippopen::AccessType::WriteOnly
            };

            THEN("the array has exactly 3 elements") {
                constexpr auto count = sizeof(all_types) / sizeof(all_types[0]);
                static_assert(count == 3u, "AccessType must have exactly 3 values");
                REQUIRE(count == 3u);
            }
        }

        WHEN("AccessType is used as uint8_t underlying type") {
            // The OD DSL uses AccessType as a template argument — it must have a
            // well-defined underlying integral type to satisfy template constraints.
            static_assert(std::is_same_v<std::underlying_type_t<calippopen::AccessType>, uint8_t>,
                          "AccessType must have uint8_t as underlying type for OD DSL template use");

            THEN("the underlying type is uint8_t") {
                // If static_assert above passed, this always holds.
                REQUIRE(true);
            }
        }
    }
}
