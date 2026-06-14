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

class EnvelopeRecorder {
public:
    static const uint32_t kBinMs = 250;      // 4 Hz envelope
    static const size_t kCapacity = 512;     // ~128 s of 250 ms bins

    // Feed one dBA sample at time nowMs. Completed bins are flushed to the ring
    // as the clock advances past them.
    void addSample(float dBA, uint32_t nowMs);

    // Number of bins currently retained (saturates at kCapacity).
    uint32_t count() const { return count_; }

    // The i-th retained bin byte, oldest first (0 <= i < count()).
    uint8_t byteAt(size_t i) const;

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
