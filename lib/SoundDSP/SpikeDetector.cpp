#include "SpikeDetector.h"
#include <math.h>

float SpikeDetector::enterThreshold(float baselineDb) const {
    // If the baseline isn't established yet, fall back to the absolute floor only.
    float relative = isnan(baselineDb) ? cfg_.absoluteFloorDb
                                       : baselineDb + cfg_.relativeThresholdDb;
    return relative > cfg_.absoluteFloorDb ? relative : cfg_.absoluteFloorDb;
}

void SpikeDetector::fill(SpikeEvent& out, uint32_t durationMs) const {
    out.peakDb = peakDb_;
    out.startBaselineDb = startBaselineDb_;
    out.startMs = startMs_;
    out.durationMs = durationMs;
}

SpikeSignal SpikeDetector::update(float dBA, float baselineDb, uint32_t nowMs,
                                  SpikeEvent& out) {
    if (!spiking_) {
        if (dBA >= enterThreshold(baselineDb)) {
            spiking_ = true;
            armed_ = false;
            startMs_ = nowMs;
            startBaselineDb_ = baselineDb;
            peakDb_ = dBA;
        }
        return SpikeSignal::None;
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
            fill(out, duration);
            return SpikeSignal::Ended;
        }
        return SpikeSignal::None;
    }

    // Still above the exit threshold: arm the onset once the event has lasted
    // long enough to be worth a notification.
    if (!armed_ && (nowMs - startMs_) >= cfg_.armingMs) {
        armed_ = true;
        fill(out, 0);
        return SpikeSignal::Started;
    }
    return SpikeSignal::None;
}
