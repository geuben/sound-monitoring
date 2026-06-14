#pragma once
#include <stdint.h>

#include <string>

// Framework-agnostic, host-testable. Generates per-event ids of the form
// "<nonce>-<seq>" (ADR 0011). The nonce is randomised once per boot so the
// monotonic sequence can't collide across reboots (millis() resets); the
// backend correlates the onset and completion messages on this id.

class EventId {
public:
    EventId() = default;
    explicit EventId(const std::string& nonce) : nonce_(nonce) {}

    // Re-seed the nonce (and restart the sequence) once boot entropy is available.
    void seed(const std::string& nonce) {
        nonce_ = nonce;
        seq_ = 0;
    }

    std::string next() {
        return nonce_ + "-" + std::to_string(++seq_);
    }

private:
    std::string nonce_;
    uint32_t seq_ = 0;
};
