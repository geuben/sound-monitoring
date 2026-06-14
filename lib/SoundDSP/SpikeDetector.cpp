#include "SpikeDetector.h"
#include <math.h>

float SpikeDetector::enterThreshold(float baselineDb) const {
    // If the baseline isn't established yet, fall back to the absolute floor only.
    float relative = isnan(baselineDb) ? cfg_.absoluteFloorDb
                                       : baselineDb + cfg_.relativeThresholdDb;
    return relative > cfg_.absoluteFloorDb ? relative : cfg_.absoluteFloorDb;
}

bool SpikeDetector::update(float dBA, float baselineDb, uint32_t nowMs,
                           SpikeEvent& out) {
    if (!spiking_) {
        if (dBA >= enterThreshold(baselineDb)) {
            spiking_ = true;
            startMs_ = nowMs;
            startBaselineDb_ = baselineDb;
            peakDb_ = dBA;
        }
        return false;
    }

    // Currently inside a spike.
    if (dBA > peakDb_) peakDb_ = dBA;

    // Exit threshold is anchored to the baseline captured at spike start so a
    // drifting baseline can't strand us in a permanent spike.
    float exitThreshold = enterThreshold(startBaselineDb_) - cfg_.hysteresisDb;
    if (dBA < exitThreshold) {
        uint32_t duration = nowMs - startMs_;
        spiking_ = false;
        if (duration >= cfg_.minDurationMs) {
            out.peakDb = peakDb_;
            out.startBaselineDb = startBaselineDb_;
            out.startMs = startMs_;
            out.durationMs = duration;
            return true;
        }
    }
    return false;
}
