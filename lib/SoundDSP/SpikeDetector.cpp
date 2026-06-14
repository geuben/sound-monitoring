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
            lingering_ = false;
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
    bool loud = dBA >= exitThreshold;

    if (lingering_) {
        if (loud) {
            // Re-crossed within the linger window: same event resumes.
            lingering_ = false;
            return maybeArm(nowMs, out);
        }
        if (nowMs - lingerStartMs_ >= cfg_.lingerMs) {
            // Quiet long enough: finalize. Duration spans start -> first dip.
            uint32_t duration = lingerStartMs_ - startMs_;
            spiking_ = false;
            lingering_ = false;
            if (duration >= cfg_.minDurationMs) {
                fill(out, duration);
                return SpikeSignal::Ended;
            }
        }
        return SpikeSignal::None;
    }

    if (!loud) {
        // First dip below exit — start lingering rather than ending immediately,
        // so an oscillating pass-by stays a single event (ADR 0011).
        lingering_ = true;
        lingerStartMs_ = nowMs;
        return SpikeSignal::None;
    }

    return maybeArm(nowMs, out);
}

SpikeSignal SpikeDetector::maybeArm(uint32_t nowMs, SpikeEvent& out) {
    // Arm the onset once the event has been active long enough to notify.
    if (!armed_ && (nowMs - startMs_) >= cfg_.armingMs) {
        armed_ = true;
        fill(out, 0);
        return SpikeSignal::Started;
    }
    return SpikeSignal::None;
}
