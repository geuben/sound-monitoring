#pragma once
#include <stdint.h>
#include <math.h>

// Framework-agnostic. Maintains two things:
//   1. A rolling EMA baseline (the reference the spike detector compares against).
//      The baseline is frozen while a spike is active so loud events don't drag
//      it upward.
//   2. A windowed summary of the quiet "background" level (spike samples excluded),
//      emitted once per report interval — this is the average noise floor we report.

struct BackgroundReport {
    float meanDb;       // mean of non-spike samples over the window
    float minDb;        // quietest non-spike sample
    float maxDb;        // loudest non-spike sample
    uint32_t count;     // number of non-spike samples included
    uint32_t windowMs;  // actual window length covered
};

class BackgroundLevel {
public:
    BackgroundLevel(float emaAlpha, uint32_t reportIntervalMs)
        : alpha_(emaAlpha), reportIntervalMs_(reportIntervalMs) {}

    // Feed one sample. `isSpiking` should reflect the spike detector's state for
    // this same sample so spikes are excluded from both the baseline and the report.
    void addSample(float dBA, bool isSpiking, uint32_t nowMs);

    // Current EMA baseline. NaN until the first non-spike sample arrives.
    float baseline() const { return baselineInit_ ? baseline_ : NAN; }

    // Apply new smoothing/reporting parameters at runtime (ADR 0006). The
    // current baseline and in-progress window are preserved.
    void setConfig(float emaAlpha, uint32_t reportIntervalMs) {
        alpha_ = emaAlpha;
        reportIntervalMs_ = reportIntervalMs;
    }

    bool reportReady(uint32_t nowMs) const;

    // Returns the window summary and resets the accumulator. Call when
    // reportReady() is true. If no non-spike samples were seen, count == 0.
    BackgroundReport takeReport(uint32_t nowMs);

private:
    float alpha_;
    uint32_t reportIntervalMs_;

    float baseline_ = 0.0f;
    bool baselineInit_ = false;

    // Window accumulators (non-spike samples only).
    double sum_ = 0.0;
    float min_ = 0.0f;
    float max_ = 0.0f;
    uint32_t count_ = 0;
    uint32_t windowStartMs_ = 0;
    bool windowStarted_ = false;
};
