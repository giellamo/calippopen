#pragma once

// canopen_matchers.hpp — Catch2 custom matchers for CAN frame assertions.
//
// All matchers express domain concepts: "Heartbeat frame", "NMT Boot-Up",
// "COB-ID 0x701" — never raw socket types or kernel structs.
//
// Usage in tests:
//   REQUIRE_THAT(frame, IsHeartbeatFrame(/*node_id=*/1, NmtState::Operational));
//   REQUIRE_THAT(frame, HasCobId(0x701));

#include <cstdint>
#include <sstream>
#include <string>

#include <catch2/matchers/catch_matchers.hpp>

#include <calippopen/core/can/can_fd_frame.hpp>
#include <calippopen/core/nmt/nmt_state.hpp>

namespace calippopen::test {

// Heartbeat COB-ID = 0x700 + node_id.
inline constexpr uint32_t heartbeat_cob_id(uint8_t node_id) noexcept {
    return static_cast<uint32_t>(0x700u + node_id);
}

// NMT Boot-Up payload byte.
inline constexpr uint8_t nmt_bootup_payload() noexcept { return 0x00u; }

// NMT state wire encoding (CiA 301 Table 22).
inline constexpr uint8_t nmt_state_payload(calippopen::NmtState state) noexcept {
    switch (state) {
        case calippopen::NmtState::Stopped:         return 0x04u;
        case calippopen::NmtState::Operational:     return 0x05u;
        case calippopen::NmtState::PreOperational:  return 0x7Fu;
        default:                                    return 0xFFu; // unknown
    }
}

// ─── Matcher: COB-ID check ────────────────────────────────────────────────────

class HasCobIdMatcher : public Catch::Matchers::MatcherBase<calippopen::CanFdFrame> {
public:
    explicit HasCobIdMatcher(uint32_t expected_cob_id) : expected_{expected_cob_id} {}

    bool match(const calippopen::CanFdFrame& frame) const override {
        return frame.id == expected_;
    }

    std::string describe() const override {
        std::ostringstream ss;
        ss << "has COB-ID 0x" << std::hex << expected_;
        return ss.str();
    }

private:
    uint32_t expected_;
};

inline HasCobIdMatcher HasCobId(uint32_t cob_id) {
    return HasCobIdMatcher{cob_id};
}

// ─── Matcher: Heartbeat frame ─────────────────────────────────────────────────

// Matches a Heartbeat frame for a given node in a given NMT state.
// COB-ID must be 0x700 + node_id, first payload byte must encode the NMT state.
class IsHeartbeatFrameMatcher : public Catch::Matchers::MatcherBase<calippopen::CanFdFrame> {
public:
    IsHeartbeatFrameMatcher(uint8_t node_id, calippopen::NmtState state)
        : expected_cob_id_{heartbeat_cob_id(node_id)}
        , expected_payload_{nmt_state_payload(state)}
        , node_id_{node_id}
        , state_{state} {}

    bool match(const calippopen::CanFdFrame& frame) const override {
        return frame.id == expected_cob_id_ &&
               frame.dlc >= 1 &&
               frame.data[0] == expected_payload_;
    }

    std::string describe() const override {
        std::ostringstream ss;
        ss << "is Heartbeat frame for Node-ID " << static_cast<int>(node_id_)
           << " in state 0x" << std::hex << static_cast<int>(expected_payload_)
           << " (COB-ID 0x" << expected_cob_id_ << ")";
        return ss.str();
    }

private:
    uint32_t expected_cob_id_;
    uint8_t  expected_payload_;
    uint8_t  node_id_;
    calippopen::NmtState state_;
};

inline IsHeartbeatFrameMatcher IsHeartbeatFrame(uint8_t node_id,
                                                 calippopen::NmtState state) {
    return IsHeartbeatFrameMatcher{node_id, state};
}

// ─── Matcher: NMT Boot-Up frame ───────────────────────────────────────────────

// Matches the Boot-Up frame sent by a node upon completing initialization.
// COB-ID = 0x700 + node_id, payload byte = 0x00.
class IsBootUpFrameMatcher : public Catch::Matchers::MatcherBase<calippopen::CanFdFrame> {
public:
    explicit IsBootUpFrameMatcher(uint8_t node_id)
        : expected_cob_id_{heartbeat_cob_id(node_id)}, node_id_{node_id} {}

    bool match(const calippopen::CanFdFrame& frame) const override {
        return frame.id == expected_cob_id_ &&
               frame.dlc >= 1 &&
               frame.data[0] == nmt_bootup_payload();
    }

    std::string describe() const override {
        std::ostringstream ss;
        ss << "is NMT Boot-Up frame for Node-ID " << static_cast<int>(node_id_)
           << " (COB-ID 0x" << std::hex << expected_cob_id_ << ", payload 0x00)";
        return ss.str();
    }

private:
    uint32_t expected_cob_id_;
    uint8_t  node_id_;
};

inline IsBootUpFrameMatcher IsBootUpFrame(uint8_t node_id) {
    return IsBootUpFrameMatcher{node_id};
}

// ─── Helper: collect frames from vcan into a vector ──────────────────────────

// Reads frames from an open VcanDriver for up to `timeout_ms` milliseconds.
// Returns all frames received in that window.
// Invokes through the CanDriver driving port — never raw socket calls.
template<typename DriverT>
inline std::vector<calippopen::CanFdFrame>
collect_frames(DriverT& driver, std::chrono::milliseconds timeout) {
    std::vector<calippopen::CanFdFrame> frames;
    auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        auto result = driver.receive();
        if (result.has_value()) {
            frames.push_back(*result);
        }
    }
    return frames;
}

} // namespace calippopen::test
