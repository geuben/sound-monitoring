#pragma once
#include <stdint.h>

// Framework-agnostic (no Arduino deps) so it can be unit-tested on the host.
//
// Detects transient loud events ("spikes" — e.g. a passing motorcycle) against a
// slowly-moving baseline. Time is injected via `nowMs` rather than reading a
// clock, which keeps the logic pure and testable.

struct SpikeConfig {
    float relativeThresholdDb;  // a spike must exceed baseline by at least this
    float absoluteFloorDb;      // ...and also clear this absolute level
    float hysteresisDb;         // must fall this far below enter-threshold to end
    uint32_t minDurationMs;     // shorter events are discarded as noise
};

struct SpikeEvent {
    float peakDb;            // loudest level reached during the spike
    float startBaselineDb;   // baseline at the moment the spike started
    uint32_t startMs;        // timestamp the spike began
    uint32_t durationMs;     // how long it lasted
};

class SpikeDetector {
public:
    explicit SpikeDetector(const SpikeConfig& cfg) : cfg_(cfg) {}

    // Feed one sample. Returns true exactly once, when a qualifying spike has
    // just ended, and fills `out` with its details.
    bool update(float dBA, float baselineDb, uint32_t nowMs, SpikeEvent& out);

    bool isSpiking() const { return spiking_; }

    // Apply new thresholds at runtime (ADR 0006). Safe mid-spike: the active
    // spike continues to use the baseline it captured at start.
    void setConfig(const SpikeConfig& cfg) { cfg_ = cfg; }

private:
    float enterThreshold(float baselineDb) const;

    SpikeConfig cfg_;
    bool spiking_ = false;
    float peakDb_ = 0.0f;
    float startBaselineDb_ = 0.0f;
    uint32_t startMs_ = 0;
};
