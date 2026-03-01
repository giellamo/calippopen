#pragma once

// vcan_fixture.hpp — RAII fixture for virtual CAN interface lifecycle.
//
// Driving port: this fixture creates the infrastructure condition under which
// the CanDriver driving port (VcanDriver) can be exercised. It is infrastructure
// setup only — it does not invoke protocol logic directly.
//
// Usage:
//   VcanFixture vcan;               // brings vcan0 up in constructor
//   auto driver = vcan.open_driver(); // opens VcanDriver against vcan0
//   // ... test protocol logic via driver ...
//   // destructor tears down vcan0

#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>

namespace calippopen::test {

// Runs a shell command and returns true if exit code is zero.
inline bool run_command(std::string_view cmd) {
    return std::system(cmd.data()) == 0; // NOLINT(cert-env33-c)
}

// Captures stderr output of a shell command into a string.
// Returns {exit_code, captured_stderr}.
inline std::pair<int, std::string> capture_stderr(std::string_view cmd) {
    std::string full_cmd = std::string(cmd) + " 2>&1";
    FILE* pipe = popen(full_cmd.c_str(), "r"); // NOLINT(cert-env33-c)
    if (!pipe) {
        return {-1, ""};
    }
    std::string output;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe) != nullptr) {
        output += buf;
    }
    int exit_code = pclose(pipe);
    return {WEXITSTATUS(exit_code), output};
}

// RAII guard that brings up vcan0 before the test and tears it down after.
// Requires root or CAP_NET_ADMIN (typical in Docker CI containers).
class VcanFixture {
public:
    static constexpr std::string_view kInterface = "vcan0";

    explicit VcanFixture() {
        // Idempotent: remove stale interface if left over from a previous run.
        run_command("ip link delete vcan0 2>/dev/null || true");

        if (!run_command("modprobe vcan 2>/dev/null || true")) {
            // Non-fatal: vcan may already be loaded.
        }

        bool ok = run_command("ip link add vcan0 type vcan") &&
                  run_command("ip link set vcan0 up");
        if (!ok) {
            throw std::runtime_error(
                "VcanFixture: failed to bring up vcan0 — "
                "requires CAP_NET_ADMIN or root. "
                "Run: sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up");
        }
        is_up_ = true;
    }

    // Non-copyable, non-moveable: fixture owns the interface lifetime.
    VcanFixture(const VcanFixture&) = delete;
    VcanFixture& operator=(const VcanFixture&) = delete;
    VcanFixture(VcanFixture&&) = delete;
    VcanFixture& operator=(VcanFixture&&) = delete;

    ~VcanFixture() {
        if (is_up_) {
            run_command("ip link set vcan0 down 2>/dev/null || true");
            run_command("ip link delete vcan0 2>/dev/null || true");
            is_up_ = false;
        }
    }

    // Returns true if vcan0 is currently up.
    [[nodiscard]] bool is_up() const noexcept { return is_up_; }

    // Interface name as a C-string for use with VcanDriver::open().
    [[nodiscard]] static constexpr const char* interface_name() noexcept {
        return "vcan0";
    }

private:
    bool is_up_{false};
};

// Lighter variant: asserts vcan0 is already up (for tests that set up
// vcan0 externally, e.g. CI environment). Does not tear down on destruction.
class VcanAssumed {
public:
    explicit VcanAssumed() {
        bool up = run_command("ip link show vcan0 up >/dev/null 2>&1");
        if (!up) {
            throw std::runtime_error(
                "VcanAssumed: vcan0 is not up. "
                "Start it with: sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up");
        }
    }

    [[nodiscard]] static constexpr const char* interface_name() noexcept {
        return "vcan0";
    }
};

} // namespace calippopen::test
