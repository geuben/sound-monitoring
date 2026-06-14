#pragma once
#include <stdint.h>

// Framework-agnostic (no Arduino deps) so it can be unit-tested on the host.
//
// The set of runtime-tunable parameters (ADR 0006). Compile-time defaults live in
// src/config.h and are loaded into a NodeConfig at boot; the values can then be
// changed remotely over MQTT and persisted to flash. Bounds below guard against a
// bad publish bricking the node's behaviour.

struct NodeConfig {
    // Calibration (ADR 0002)
    float calOffsetDb;
    float adcFullscaleV;
    // Background level (ADR 0003)
    float emaAlpha;
    uint32_t reportMs;
    // Spike detection (ADR 0004)
    float spikeRelDb;
    float spikeFloorDb;
    float spikeHystDb;
    uint32_t spikeMinMs;
    // Two-phase event capture (ADR 0011)
    uint32_t spikeArmingMs;
    uint32_t spikeLingerMs;
};

// Inclusive bounds used by validate()/clampConfig().
namespace nodecfg {
constexpr float kCalOffsetMin = -50.0f, kCalOffsetMax = 50.0f;
constexpr float kAdcFullscaleMin = 0.5f, kAdcFullscaleMax = 5.0f;
constexpr float kEmaAlphaMin = 0.0001f, kEmaAlphaMax = 1.0f;
constexpr uint32_t kReportMsMin = 1000u, kReportMsMax = 3600000u;
constexpr float kSpikeRelMin = 0.0f, kSpikeRelMax = 60.0f;
constexpr float kSpikeFloorMin = 0.0f, kSpikeFloorMax = 130.0f;
constexpr float kSpikeHystMin = 0.0f, kSpikeHystMax = 30.0f;
constexpr uint32_t kSpikeMinMsMin = 0u, kSpikeMinMsMax = 60000u;
constexpr uint32_t kSpikeArmingMsMin = 0u, kSpikeArmingMsMax = 60000u;
constexpr uint32_t kSpikeLingerMsMin = 0u, kSpikeLingerMsMax = 60000u;
}  // namespace nodecfg

// True iff every field is within its bounds.
bool validateConfig(const NodeConfig& c);

// Pull every out-of-range field back to its nearest bound, in place.
void clampConfig(NodeConfig& c);
