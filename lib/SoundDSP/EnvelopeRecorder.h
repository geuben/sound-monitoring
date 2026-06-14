#pragma once
#include <stddef.h>
#include <stdint.h>

#include "EnvelopeCodec.h"

// Framework-agnostic (no Arduino deps) so it can be unit-tested on the host.
//
// Always-on recorder of a decimated sound envelope (ADR 0011). Incoming 20 Hz
// dBA samples are max-held into fixed 250 ms bins (4 Hz), one byte per bin
// (EnvelopeCodec), kept in a ring buffer. The ring holds enough history for a
// 10 s pre-roll + a capped event + 10 s post-roll so an event window can be
// snapshotted after the fact. Max-hold (not mean) preserves the transient peaks
// that matter for noise nuisance.

// A snapshotted event window: the decimated bytes plus where they sit in time
// relative to the event start (t0Ms is negative for the pre-roll).
struct EnvelopeWindow {
    uint8_t bytes[512];
    uint32_t count;
    int32_t t0Ms;   // offset of first byte relative to the event start
    uint16_t hz;    // envelope rate (4)
};

class EnvelopeRecorder {
public:
    static const uint32_t kBinMs = 250;      // 4 Hz envelope
    static const size_t kCapacity = 512;     // ~128 s of 250 ms bins
    static const uint32_t kPreRollMs = 10000;     // history captured before an event
    static const uint32_t kMaxWindowMs = 120000;  // cap on total snapshot window

    // Feed one dBA sample at time nowMs. Completed bins are flushed to the ring
    // as the clock advances past them.
    void addSample(float dBA, uint32_t nowMs);

    // Number of bins currently retained (saturates at kCapacity).
    uint32_t count() const { return count_; }

    // The i-th retained bin byte, oldest first (0 <= i < count()).
    uint8_t byteAt(size_t i) const;

    // Snapshot the envelope for an event into `out`: every retained bin whose
    // time falls in [startMs - kPreRollMs, nowMs]. t0Ms is the first bin's time
    // relative to startMs (negative across the pre-roll).
    void snapshot(uint32_t startMs, uint32_t nowMs, EnvelopeWindow& out) const;

private:
    struct Bin {
        uint32_t tMs;  // bin start time
        uint8_t b;     // encoded max dBA for the bin
    };

    void push(uint32_t tMs, uint8_t b);

    Bin ring_[kCapacity];
    size_t head_ = 0;       // index of oldest retained bin
    uint32_t count_ = 0;    // number retained

    bool binOpen_ = false;
    uint32_t curBin_ = 0;   // bin index (nowMs / kBinMs) being accumulated
    float curMax_ = 0.0f;   // running max dBA for the open bin
};
