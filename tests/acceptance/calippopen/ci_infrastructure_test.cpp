// ci_infrastructure_test.cpp — Acceptance tests for CMake bootstrap and cross-compile
// infrastructure (US-01, US-02, AC-01a/b/c, AC-02a/b, AC-05b).
//
// These tests validate the developer-facing toolchain experience — the observable
// outcome is "build succeeds / fails with the right error", not protocol behaviour.
//
// Tags:
//   [compile-time]  — invokes the compiler as a subprocess
//   [cross-compile] — requires arm-none-eabi-g++ 12+ in PATH
//   [pending]       — not yet implementable; skipped until enabled one at a time
//
// Technique for compiler-diagnostic tests:
//   1. Write a small .cpp snippet to a temp file.
//   2. Invoke the compiler with -std=c++20 against it.
//   3. Assert compilation fails and stderr contains the expected diagnostic text.
//
// This is the standard technique for testing compiler diagnostics in C++ projects.
// No mocks. The compiler is the real compiler. The error is the real error.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "helpers/vcan_fixture.hpp" // for capture_stderr helper

namespace fs = std::filesystem;
using calippopen::test::capture_stderr;
using calippopen::test::run_command;

// ─── Helper: write snippet + compile + capture result ─────────────────────────

struct CompileResult {
    int  exit_code;
    std::string output; // stdout + stderr combined
    bool failed() const noexcept { return exit_code != 0; }
    bool succeeded() const noexcept { return exit_code == 0; }
};

// Writes `source` to a temp file, compiles it with the given flags,
// returns the combined compiler output and exit code.
// Uses the Linux host compiler (g++) unless `compiler` is overridden.
inline CompileResult compile_snippet(const std::string& source,
                                     const std::string& extra_flags = "",
                                     const std::string& compiler = "g++") {
    // Write snippet to a temp file.
    auto tmp = fs::temp_directory_path() / "calippopen_diag_test.cpp";
    {
        std::ofstream f(tmp);
        f << source;
    }

    // Build include path so the snippet can reach calippopen headers.
    // CMAKE_SOURCE_DIR is injected by CMakeLists.txt via target_compile_definitions.
    std::string include_path = std::string("-I") + CMAKE_SOURCE_DIR + "/include";

    std::string cmd = compiler
        + " -std=c++20 " + include_path + " " + extra_flags
        + " -c " + tmp.string() + " -o /dev/null 2>&1";

    auto [exit_code, output] = capture_stderr(cmd);
    fs::remove(tmp);
    return {exit_code, output};
}

// ─── US-01 AC-01c: CMake version enforcement ──────────────────────────────────

SCENARIO("Build system rejects CMake older than 3.28",
         "[compile-time][pending]") {

    GIVEN("a CMakeLists.txt that declares cmake_minimum_required(VERSION 3.28)") {
        // This is verified by inspection of the project's root CMakeLists.txt.
        // The acceptance test validates the policy is present — the crafter must
        // ensure cmake_minimum_required is the first non-comment line.

        std::ifstream cmake_lists(std::string(CMAKE_SOURCE_DIR) + "/CMakeLists.txt");
        REQUIRE(cmake_lists.is_open());
        std::string content{std::istreambuf_iterator<char>(cmake_lists),
                            std::istreambuf_iterator<char>{}};

        WHEN("the CMakeLists.txt is inspected for the minimum version declaration") {

            THEN("cmake_minimum_required VERSION 3.28 is present") {
                REQUIRE(content.find("cmake_minimum_required") != std::string::npos);
                REQUIRE(content.find("3.28") != std::string::npos);
            }
        }
    }
}

// ─── US-02 AC-02a: No #ifdef in shared headers ────────────────────────────────

SCENARIO("Shared calippopen headers contain no preprocessor platform guards",
         "[compile-time][pending]") {

    GIVEN("the calippopen::core include directory") {
        const std::string core_include = std::string(CMAKE_SOURCE_DIR) + "/include/calippopen/core";

        WHEN("searched for #ifdef and #if defined directives") {
            // Walk every .hpp file under include/calippopen/core.
            bool found_ifdef = false;
            bool found_if_defined = false;
            std::string offending_file;
            std::string offending_line;

            for (const auto& entry : fs::recursive_directory_iterator(core_include)) {
                if (entry.path().extension() != ".hpp") continue;

                std::ifstream f(entry.path());
                std::string line;
                int line_num = 0;
                while (std::getline(f, line)) {
                    ++line_num;
                    if (line.find("#ifdef") != std::string::npos) {
                        found_ifdef = true;
                        offending_file = entry.path().string();
                        offending_line = std::to_string(line_num) + ": " + line;
                    }
                    if (line.find("#if defined") != std::string::npos) {
                        found_if_defined = true;
                        offending_file = entry.path().string();
                        offending_line = std::to_string(line_num) + ": " + line;
                    }
                }
            }

            THEN("#ifdef does not appear in any shared header") {
                INFO("Offending file: " << offending_file);
                INFO("Offending line: " << offending_line);
                REQUIRE_FALSE(found_ifdef);
            }

            AND_THEN("#if defined does not appear in any shared header") {
                INFO("Offending file: " << offending_file);
                INFO("Offending line: " << offending_line);
                REQUIRE_FALSE(found_if_defined);
            }
        }
    }
}

// ─── US-02 AC-02b: Same file compiles on both targets ────────────────────────

SCENARIO("The shared od/device_od.hpp header compiles on both Linux and MCU toolchains",
         "[compile-time][cross-compile][pending]") {

    GIVEN("od/device_od.hpp is the single source of truth for the OD definition") {
        // The snippet includes the shared header under both toolchain conditions.
        const std::string snippet = R"cpp(
// Linux target compilation check
#include <calippopen/core/od/od_entry.hpp>
#include <calippopen/core/od/od_map.hpp>
#include <calippopen/core/od/access_type.hpp>
#include <cstdint>

using TestOd = calippopen::OdMap<
    calippopen::OdEntry<0x1017, 0, uint16_t,
                        calippopen::AccessType::ReadWrite, uint16_t{1000}>
>;

// Verify the OD compiles to a type — no static_assert failure means no duplicate or error.
static_assert(TestOd::has<0x1017, 0>(), "OD entry must exist after compilation");
)cpp";

        WHEN("the snippet is compiled with g++ 12 (Linux toolchain)") {
            auto result = compile_snippet(snippet, "-Wall -Wextra -Werror");

            THEN("the Linux build succeeds with zero warnings") {
                INFO("Compiler output: " << result.output);
                REQUIRE(result.succeeded());
            }
        }

        WHEN("the snippet is compiled with arm-none-eabi-g++ 12 (MCU toolchain)") {
            auto result = compile_snippet(
                snippet,
                "-Wall -Wextra -Werror -ffreestanding -fno-exceptions -fno-rtti "
                "-mcpu=cortex-m4 -mthumb",
                "arm-none-eabi-g++"
            );

            THEN("the MCU build succeeds with zero warnings and no hosted stdlib dependency") {
                INFO("Compiler output: " << result.output);
                REQUIRE(result.succeeded());
            }
        }
    }
}

// ─── US-05 AC-05b: Missing concept method produces named error ────────────────

SCENARIO("A CAN driver missing a required method produces a readable compile-time error naming the concept",
         "[compile-time][pending]") {

    GIVEN("a driver struct that implements receive(), open(), and close() but not send()") {
        const std::string snippet = R"cpp(
#include <calippopen/core/can/can_driver.hpp>
#include <calippopen/core/can/can_fd_frame.hpp>
#include <calippopen/core/can/driver_error.hpp>
#include <expected>

struct IncompleteDriver {
    // send() is intentionally missing to trigger a concept violation.
    std::expected<calippopen::CanFdFrame, calippopen::DriverError> receive();
    std::expected<void, calippopen::DriverError> open();
    void close();
};

// This static_assert must fail — IncompleteDriver does not satisfy CanDriver.
static_assert(calippopen::CanDriver<IncompleteDriver>,
              "IncompleteDriver must satisfy CanDriver");
)cpp";

        WHEN("this driver is instantiated with the CanDriver concept") {
            auto result = compile_snippet(snippet, "-std=c++20");

            THEN("compilation fails") {
                REQUIRE(result.failed());

                AND_THEN("the compiler output names the CanDriver concept") {
                    INFO("Compiler output: " << result.output);
                    bool names_concept =
                        result.output.find("CanDriver") != std::string::npos;
                    REQUIRE(names_concept);
                }

                AND_THEN("the compiler output names the missing send method") {
                    INFO("Compiler output: " << result.output);
                    bool names_method =
                        result.output.find("send") != std::string::npos;
                    REQUIRE(names_method);
                }
            }
        }
    }
}

// ─── US-02 / AC-03a: OD duplicate index produces named static_assert ──────────

SCENARIO("A developer who declares two OD entries at the same index gets a readable compile-time error",
         "[compile-time][pending]") {

    GIVEN("an OD definition with two entries at index 0x1017 subindex 0") {
        const std::string snippet = R"cpp(
#include <calippopen/core/od/od_entry.hpp>
#include <calippopen/core/od/od_map.hpp>
#include <calippopen/core/od/access_type.hpp>
#include <cstdint>

// Two entries at the same index — must be a compile error.
using BadOd = calippopen::OdMap<
    calippopen::OdEntry<0x1017, 0, uint16_t,
                        calippopen::AccessType::ReadWrite, uint16_t{1000}>,
    calippopen::OdEntry<0x1017, 0, uint16_t,
                        calippopen::AccessType::ReadWrite, uint16_t{500}>
>;
)cpp";

        WHEN("this OD is compiled") {
            auto result = compile_snippet(snippet);

            THEN("compilation fails") {
                REQUIRE(result.failed());

                AND_THEN("the error output mentions duplicate OD entry") {
                    INFO("Compiler output: " << result.output);
                    bool mentions_duplicate =
                        result.output.find("duplicate") != std::string::npos ||
                        result.output.find("Duplicate") != std::string::npos;
                    REQUIRE(mentions_duplicate);
                }

                AND_THEN("the error output names the conflicting index 0x1017") {
                    INFO("Compiler output: " << result.output);
                    bool names_index =
                        result.output.find("0x1017") != std::string::npos ||
                        result.output.find("1017") != std::string::npos;
                    REQUIRE(names_index);
                }
            }
        }
    }
}

// ─── OD type mismatch produces named static_assert ───────────────────────────

SCENARIO("A developer who uses the wrong type for a standard OD entry gets a readable compile-time error",
         "[compile-time][pending]") {

    GIVEN("an OD entry at 0x1017 subindex 0 declared with uint32_t instead of uint16_t") {
        // HeartbeatProducerTime (0x1017/0) is defined by CiA 301 as uint16_t.
        // If the OD DSL enforces this constraint, using uint32_t must fail.
        const std::string snippet = R"cpp(
#include <calippopen/core/od/od_entry.hpp>
#include <calippopen/core/od/od_map.hpp>
#include <calippopen/core/od/access_type.hpp>
#include <calippopen/core/od/standard_entries.hpp>
#include <cstdint>

// The OD DSL must detect that HeartbeatProducerTime (0x1017/0) must be uint16_t.
// Using uint32_t here should produce a static_assert with the expected type named.
using MalformedOd = calippopen::OdMap<
    calippopen::OdEntry<0x1017, 0, uint32_t,   // WRONG type for HeartbeatProducerTime
                        calippopen::AccessType::ReadWrite, uint32_t{1000}>
>;
)cpp";

        WHEN("this OD is compiled") {
            auto result = compile_snippet(snippet);

            THEN("compilation fails with a type mismatch error") {
                REQUIRE(result.failed());

                AND_THEN("the error output names the expected type uint16_t") {
                    INFO("Compiler output: " << result.output);
                    bool names_expected_type =
                        result.output.find("uint16_t") != std::string::npos;
                    REQUIRE(names_expected_type);
                }

                AND_THEN("the error output identifies the OD index 0x1017") {
                    INFO("Compiler output: " << result.output);
                    bool names_index =
                        result.output.find("0x1017") != std::string::npos ||
                        result.output.find("1017") != std::string::npos;
                    REQUIRE(names_index);
                }
            }
        }
    }
}

// ─── US-01 AC-01a / AC-01b: FetchContent CMake targets ───────────────────────

SCENARIO("Both Linux and MCU CMake targets configure and build without errors",
         "[compile-time][cross-compile][pending]") {

    GIVEN("a CMakeLists.txt that adds calippopen via FetchContent") {
        // This scenario is run by examining the cmake build output stored in CI artifacts.
        // The build itself runs as a CMake target (linux_test, mcu) — not driven here.
        // What we validate: the build artifacts exist and are named correctly.
        const std::string build_dir = CMAKE_BINARY_DIR;

        WHEN("the linux_test CMake target has been built") {
            bool linux_test_exists =
                fs::exists(build_dir + "/linux/calippopen_linux_test") ||
                fs::exists(build_dir + "/calippopen_linux_test");

            THEN("the linux_test binary exists in the build directory") {
                REQUIRE(linux_test_exists);
            }
        }

        WHEN("the mcu CMake target has been built") {
            bool mcu_elf_exists =
                fs::exists(build_dir + "/mcu/calippopen_mcu.elf") ||
                fs::exists(build_dir + "/calippopen_mcu.elf");

            THEN("the MCU ELF binary exists in the build directory") {
                REQUIRE(mcu_elf_exists);
            }
        }
    }
}

// ─── Property: freestanding flags compile all core headers ───────────────────

// @property — universal invariant: for any header in calippopen::core,
// compilation with -ffreestanding must succeed.
// Tagged @property to signal the DELIVER crafter to implement with a generator
// that walks the include directory and parameterises over all .hpp files.

SCENARIO("Any calippopen::core header compiles cleanly under freestanding constraints",
         "[compile-time][cross-compile][pending]") {

    // NOTE to DELIVER crafter: this scenario is @property-shaped.
    // Implement as a parameterised test that generates one compile_snippet per .hpp file
    // found under include/calippopen/core/. The generator ensures new headers are
    // automatically checked without updating this test.

    GIVEN("each header file under include/calippopen/core/") {
        const std::string core_include = std::string(CMAKE_SOURCE_DIR) + "/include/calippopen/core";
        std::vector<fs::path> headers;
        for (const auto& entry : fs::recursive_directory_iterator(core_include)) {
            if (entry.path().extension() == ".hpp") {
                headers.push_back(entry.path());
            }
        }
        REQUIRE_FALSE(headers.empty()); // there must be at least one header

        WHEN("each header is compiled with arm-none-eabi-g++ freestanding flags") {
            std::vector<std::string> failures;
            for (const auto& hdr : headers) {
                std::string snippet = "#include <" + hdr.string() + ">\n";
                auto result = compile_snippet(
                    snippet,
                    "-Wall -Wextra -Werror -ffreestanding -fno-exceptions -fno-rtti "
                    "-mcpu=cortex-m4 -mthumb",
                    "arm-none-eabi-g++"
                );
                if (result.failed()) {
                    failures.push_back(hdr.filename().string() + ": " + result.output);
                }
            }

            THEN("all headers compile without warnings or errors") {
                INFO("Failures: " << [&]{
                    std::string s;
                    for (const auto& f : failures) s += f + "\n";
                    return s;
                }());
                REQUIRE(failures.empty());
            }
        }
    }
}

// ─── Error: VcanDriver open on wrong interface name ──────────────────────────

SCENARIO("Developer sees a meaningful error when the CAN interface name is misspelled",
         "[integration][pending]") {

    GIVEN("a developer attempts to open a non-existent CAN interface") {
        WHEN("VcanDriver is opened with interface name 'vcan99' which does not exist") {
            auto result = calippopen::VcanDriver::open("vcan99");

            THEN("the open call returns an error") {
                REQUIRE_FALSE(result.has_value());
            }

            AND_THEN("the error message names the requested interface") {
                REQUIRE(result.error().message().find("vcan99") != std::string::npos);
            }
        }
    }
}
