#include "BackgroundLevel.h"

void BackgroundLevel::addSample(float dBA, bool isSpiking, uint32_t nowMs) {
    if (!windowStarted_) {
        windowStartMs_ = nowMs;
        windowStarted_ = true;
    }

    // Spikes are excluded from both the baseline and the background summary.
    if (isSpiking) return;

    // EMA baseline.
    if (!baselineInit_) {
        baseline_ = dBA;
        baselineInit_ = true;
    } else {
        baseline_ += alpha_ * (dBA - baseline_);
    }

    // Window accumulation.
    if (count_ == 0) {
        min_ = max_ = dBA;
    } else {
        if (dBA < min_) min_ = dBA;
        if (dBA > max_) max_ = dBA;
    }
    sum_ += dBA;
    count_++;
}

bool BackgroundLevel::reportReady(uint32_t nowMs) const {
    return windowStarted_ && (nowMs - windowStartMs_) >= reportIntervalMs_;
}

BackgroundReport BackgroundLevel::takeReport(uint32_t nowMs) {
    BackgroundReport r;
    r.count = count_;
    r.windowMs = windowStarted_ ? (nowMs - windowStartMs_) : 0;
    if (count_ > 0) {
        r.meanDb = static_cast<float>(sum_ / count_);
        r.minDb = min_;
        r.maxDb = max_;
    } else {
        r.meanDb = r.minDb = r.maxDb = NAN;
    }

    // Reset the window.
    sum_ = 0.0;
    count_ = 0;
    windowStartMs_ = nowMs;
    windowStarted_ = true;
    return r;
}
