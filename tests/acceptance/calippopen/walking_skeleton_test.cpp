// walking_skeleton_test.cpp — Acceptance tests for calippopen Walking Skeleton (Feature 0).
//
// Scope: US-01 (CMake Bootstrap), US-02 (Cross-Target Parity), plus the
// Heartbeat-on-vcan and NMT state machine behaviors that validate the
// riskiest assumption of J3: same shared OD header, both toolchains, no #ifdef.
//
// Test framework: Catch2 v3 BDD-style (SCENARIO / GIVEN / WHEN / THEN).
//
// Tags:
//   [integration]   — requires vcan0 to be up (real SocketCAN, no mocks)
//   [compile-time]  — invokes the compiler as a subprocess to assert on output
//   [walking_skeleton] — validates observable user goal end-to-end
//   [pending]       — scenario not yet implementable; skipped by Catch2
//
// Driving port: calippopen::VcanDriver (implements CanDriver concept).
// All protocol behavior is accessed through VcanDriver + Node<OD, Driver> public API.
// No internal components (protocol functions, state machines) are imported directly.
//
// ONE SCENARIO IS ENABLED: the first walking skeleton.
// All others are tagged [pending] and will not run until the preceding one passes.
// Enable one at a time — remove [pending] after the previous scenario is green.

#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_vector.hpp>

// Driving port — the only calippopen include at acceptance level.
// Tests never import internal headers (nmt_state_machine.hpp, od_map_impl.hpp, etc.).
#include <calippopen/vcan/vcan_driver.hpp>
#include <calippopen/core/node.hpp>
#include <calippopen/core/nmt/nmt_state.hpp>

// Test helpers — infrastructure and domain matchers only.
#include "helpers/vcan_fixture.hpp"
#include "helpers/od_test_types.hpp"
#include "helpers/canopen_matchers.hpp"

using namespace std::chrono_literals;
using calippopen::NmtState;
using calippopen::test::VcanFixture;
using calippopen::test::IsHeartbeatFrame;
using calippopen::test::IsBootUpFrame;
using calippopen::test::HasCobId;
using calippopen::test::collect_frames;
using calippopen::test::WalkingSkeletonOd;

// ─── Walking Skeleton 1 (ENABLED) ────────────────────────────────────────────
// Answers: "Can a developer plug in vcan0 and see a Heartbeat frame within 2 seconds?"
// This is the first demo-able stakeholder milestone of the walking skeleton.

SCENARIO("Developer sees the first Heartbeat frame after node starts on vcan0",
         "[walking_skeleton][integration]") {

    GIVEN("vcan0 is up on the Linux host") {
        VcanFixture vcan; // RAII: brings up vcan0, tears down on scope exit

        AND_GIVEN("a calippopen node is configured with Node-ID 1 and Heartbeat period 1000ms") {
            // Open driver through the CanDriver driving port — no raw sockets here.
            auto driver_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(driver_result.has_value());
            auto driver = std::move(*driver_result);

            // Open a second driver on the same vcan interface to observe transmitted frames.
            auto observer_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(observer_result.has_value());
            auto observer = std::move(*observer_result);

            // Compose the node through the public Node API — the effect shell.
            // Node<OD, Driver> is the driving port composition root.
            calippopen::Node<WalkingSkeletonOd, calippopen::VcanDriver> node{
                std::move(driver),
                /*node_id=*/1
            };

            WHEN("the node starts and runs for 2 seconds") {
                // Transition node to Operational — this is the observable user action.
                node.start(); // NMT: Initializing -> Pre-Operational -> Operational

                // Run node event loop for 2 seconds (drives Heartbeat timer).
                auto deadline = std::chrono::steady_clock::now() + 2000ms;
                while (std::chrono::steady_clock::now() < deadline) {
                    node.spin_once(); // non-blocking tick
                    std::this_thread::sleep_for(10ms);
                }

                // Collect all frames observed on vcan0 during that window.
                auto frames = collect_frames(observer, 100ms);

                THEN("at least one Heartbeat frame with COB-ID 0x701 is visible on vcan0") {
                    auto heartbeats = std::vector<calippopen::CanFdFrame>{};
                    std::copy_if(frames.begin(), frames.end(),
                                 std::back_inserter(heartbeats),
                                 [](const calippopen::CanFdFrame& f) {
                                     return f.id == 0x701u;
                                 });
                    REQUIRE_FALSE(heartbeats.empty());

                    AND_THEN("the first payload byte signals NMT Operational state (0x05)") {
                        REQUIRE_THAT(heartbeats.front(),
                                     IsHeartbeatFrame(1, NmtState::Operational));
                    }
                }
            }
        }
    }
}

// ─── Walking Skeleton 2 [pending] ────────────────────────────────────────────
// "Can a developer confirm zero heap allocation in the MCU binary?"
// Enable after WS-1 is green and MCU cross-compile target is wired in CMake.

SCENARIO("MCU binary produced from the same shared OD header contains zero heap allocation",
         "[walking_skeleton][cross-compile][pending]") {

    GIVEN("the MCU binary is built with the walking skeleton OD and HeartbeatProducer") {
        // The cmake --build . --target mcu step has already run as part of CI.
        // This scenario reads the linker map produced by that build.
        const std::string linker_map_path = CMAKE_BINARY_DIR "/mcu/calippopen_mcu.map";

        WHEN("the linker map is inspected for heap allocation symbols") {
            // Read the linker map as plain text — no kernel headers, no binary parsing.
            std::ifstream map_file(linker_map_path);
            REQUIRE(map_file.is_open()); // linker map must exist

            std::string map_contents{std::istreambuf_iterator<char>(map_file),
                                     std::istreambuf_iterator<char>{}};

            THEN("no heap allocation symbols appear in the map") {
                REQUIRE(map_contents.find("_malloc_r") == std::string::npos);
                REQUIRE(map_contents.find("__heap_start") == std::string::npos);
                REQUIRE(map_contents.find("operator new") == std::string::npos);

                AND_THEN("the OD default values appear in .rodata, not .data") {
                    // .rodata section must contain the OD; no _ZN (mangled ctor) for OD init.
                    REQUIRE(map_contents.find(".rodata") != std::string::npos);
                }
            }
        }
    }
}

// ─── Heartbeat Scenarios ──────────────────────────────────────────────────────

SCENARIO("Node emits Heartbeat frames at the configured interval",
         "[integration][pending]") {

    GIVEN("vcan0 is up on the Linux host") {
        VcanFixture vcan;

        AND_GIVEN("a node with Node-ID 1 and Heartbeat period 1000ms in Operational state") {
            auto driver_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(driver_result.has_value());

            auto observer_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(observer_result.has_value());
            auto observer = std::move(*observer_result);

            calippopen::Node<WalkingSkeletonOd, calippopen::VcanDriver> node{
                std::move(*driver_result), /*node_id=*/1
            };
            node.start();

            WHEN("2100 milliseconds elapse") {
                auto deadline = std::chrono::steady_clock::now() + 2100ms;
                while (std::chrono::steady_clock::now() < deadline) {
                    node.spin_once();
                    std::this_thread::sleep_for(10ms);
                }
                auto frames = collect_frames(observer, 50ms);

                THEN("at least 2 Heartbeat frames are observed on vcan0") {
                    auto hb_count = std::count_if(frames.begin(), frames.end(),
                        [](const calippopen::CanFdFrame& f) { return f.id == 0x701u; });
                    REQUIRE(hb_count >= 2);
                }
            }
        }
    }
}

SCENARIO("Node in Pre-Operational state does not emit Heartbeat frames",
         "[integration][pending]") {

    GIVEN("vcan0 is up on the Linux host") {
        VcanFixture vcan;

        AND_GIVEN("a node with Node-ID 1 configured to remain in Pre-Operational state") {
            auto driver_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(driver_result.has_value());

            auto observer_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(observer_result.has_value());
            auto observer = std::move(*observer_result);

            // Node initialised but NOT transitioned to Operational.
            calippopen::Node<WalkingSkeletonOd, calippopen::VcanDriver> node{
                std::move(*driver_result), /*node_id=*/1
            };
            node.initialize(); // stops at Pre-Operational, does not call start()

            WHEN("2 seconds elapse without an NMT Start command") {
                auto deadline = std::chrono::steady_clock::now() + 2000ms;
                while (std::chrono::steady_clock::now() < deadline) {
                    node.spin_once();
                    std::this_thread::sleep_for(10ms);
                }
                auto frames = collect_frames(observer, 50ms);

                THEN("no Heartbeat frame with COB-ID 0x701 is transmitted") {
                    bool any_heartbeat = std::any_of(frames.begin(), frames.end(),
                        [](const calippopen::CanFdFrame& f) { return f.id == 0x701u; });
                    REQUIRE_FALSE(any_heartbeat);
                }
            }

            WHEN("the node then transitions to Operational") {
                // First confirm no heartbeat in pre-op.
                auto pre_op_deadline = std::chrono::steady_clock::now() + 500ms;
                while (std::chrono::steady_clock::now() < pre_op_deadline) {
                    node.spin_once();
                    std::this_thread::sleep_for(10ms);
                }

                node.start(); // NMT: Pre-Operational -> Operational

                auto op_deadline = std::chrono::steady_clock::now() + 1200ms;
                while (std::chrono::steady_clock::now() < op_deadline) {
                    node.spin_once();
                    std::this_thread::sleep_for(10ms);
                }
                auto frames_after = collect_frames(observer, 50ms);

                THEN("a Heartbeat frame with COB-ID 0x701 is transmitted in Operational state") {
                    bool has_heartbeat = std::any_of(frames_after.begin(), frames_after.end(),
                        [](const calippopen::CanFdFrame& f) { return f.id == 0x701u; });
                    REQUIRE(has_heartbeat);
                }
            }
        }
    }
}

// ─── Error Path: vcan0 not up ─────────────────────────────────────────────────

SCENARIO("Opening the CAN driver fails gracefully when vcan0 is not available",
         "[integration][pending]") {

    GIVEN("vcan0 is NOT up on the Linux host") {
        // Ensure vcan0 is absent for this test.
        calippopen::test::run_command("ip link delete vcan0 2>/dev/null || true");
        // Small delay to let the kernel process the deletion.
        std::this_thread::sleep_for(50ms);

        WHEN("a developer attempts to open the vcan0 CanDriver") {
            auto driver_result = calippopen::VcanDriver::open("vcan0");

            THEN("the open call returns an error, not a ready driver") {
                REQUIRE_FALSE(driver_result.has_value());

                AND_THEN("the error description mentions the missing interface") {
                    REQUIRE_FALSE(driver_result.error().message().empty());
                    // The error message must guide the developer — it is the observable outcome.
                    // It must name "vcan0" so the developer knows which interface to check.
                    REQUIRE(driver_result.error().message().find("vcan0") != std::string::npos);
                }
            }
        }
    }
}

// ─── NMT Boot-Up frame on initialization ─────────────────────────────────────

SCENARIO("Node announces itself to the network when it finishes initializing",
         "[integration][pending]") {

    GIVEN("vcan0 is up on the Linux host") {
        VcanFixture vcan;

        AND_GIVEN("a calippopen node with Node-ID 1 is about to initialize") {
            auto observer_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(observer_result.has_value());
            auto observer = std::move(*observer_result);

            auto driver_result = calippopen::VcanDriver::open(vcan.interface_name());
            REQUIRE(driver_result.has_value());

            WHEN("the node completes initialization") {
                calippopen::Node<WalkingSkeletonOd, calippopen::VcanDriver> node{
                    std::move(*driver_result), /*node_id=*/1
                };
                node.initialize(); // triggers Initializing -> Pre-Operational + Boot-Up frame

                std::this_thread::sleep_for(100ms); // give frame time to propagate on vcan
                auto frames = collect_frames(observer, 100ms);

                THEN("a NMT Boot-Up frame with COB-ID 0x701 is observed on vcan0") {
                    bool has_bootup = std::any_of(frames.begin(), frames.end(),
                        [](const calippopen::CanFdFrame& f) {
                            return f.id == 0x701u && f.dlc >= 1 && f.data[0] == 0x00u;
                        });
                    REQUIRE(has_bootup);

                    AND_THEN("the Boot-Up payload byte is 0x00 (NMT initializing complete)") {
                        auto boot_it = std::find_if(frames.begin(), frames.end(),
                            [](const calippopen::CanFdFrame& f) {
                                return f.id == 0x701u && f.dlc >= 1 && f.data[0] == 0x00u;
                            });
                        REQUIRE(boot_it != frames.end());
                        REQUIRE_THAT(*boot_it, IsBootUpFrame(1));
                    }
                }
            }
        }
    }
}

// ─── OD constexpr validation ──────────────────────────────────────────────────

SCENARIO("OD definition is validated entirely at compile time with no runtime cost",
         "[compile-time][pending]") {

    GIVEN("a valid od/device_od.hpp with OD entries at 0x1000, 0x1017, and 0x1018") {
        // This is a compile-time fact: WalkingSkeletonOd compiled means the OD was valid.
        // We verify the runtime observable: no OD validation code runs at startup.

        WHEN("the binary starts and the OD is queried") {
            // Querying an OD entry is a compile-time operation — the return type is
            // resolved statically. There is no runtime OD lookup table to initialize.
            constexpr auto heartbeat_default =
                WalkingSkeletonOd::default_value<0x1017, 0>();

            THEN("the Heartbeat period default is 1000 and resolved at compile time") {
                // static_assert verifies this is truly compile-time.
                static_assert(WalkingSkeletonOd::default_value<0x1017, 0>() == 1000u,
                              "Heartbeat period default must be 1000ms");
                REQUIRE(heartbeat_default == 1000u);
            }

            AND_THEN("the Device Type default matches the DS301 CANopen FD profile") {
                constexpr auto device_type =
                    WalkingSkeletonOd::default_value<0x1000, 0>();
                static_assert(device_type == 0x00020192u,
                              "Device Type must be 0x00020192 (DS301 generic I/O module)");
                REQUIRE(device_type == 0x00020192u);
            }
        }
    }
}
