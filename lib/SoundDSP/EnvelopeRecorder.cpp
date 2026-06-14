#include "EnvelopeRecorder.h"

void EnvelopeRecorder::push(uint32_t tMs, uint8_t b) {
    size_t tail = (head_ + count_) % kCapacity;
    if (count_ == kCapacity) {
        // Drop the oldest to make room.
        ring_[head_] = Bin{tMs, b};
        head_ = (head_ + 1) % kCapacity;
    } else {
        ring_[tail] = Bin{tMs, b};
        count_++;
    }
}

void EnvelopeRecorder::addSample(float dBA, uint32_t nowMs) {
    uint32_t bin = nowMs / kBinMs;
    if (!binOpen_) {
        binOpen_ = true;
        curBin_ = bin;
        curMax_ = dBA;
        return;
    }
    if (bin == curBin_) {
        if (dBA > curMax_) curMax_ = dBA;
        return;
    }
    // Clock advanced into a new bin: flush the completed one, then open the new.
    push(curBin_ * kBinMs, envEncode(curMax_));
    curBin_ = bin;
    curMax_ = dBA;
}

uint8_t EnvelopeRecorder::byteAt(size_t i) const {
    return ring_[(head_ + i) % kCapacity].b;
}

void EnvelopeRecorder::snapshot(uint32_t startMs, uint32_t nowMs,
                                EnvelopeWindow& out) const {
    uint32_t windowStart = startMs > kPreRollMs ? startMs - kPreRollMs : 0;
    // Cap the total window to the trailing kMaxWindowMs so the payload stays bounded.
    uint32_t capStart = nowMs > kMaxWindowMs ? nowMs - kMaxWindowMs : 0;
    if (capStart > windowStart) windowStart = capStart;
    out.count = 0;
    out.hz = 1000 / kBinMs;
    out.t0Ms = 0;
    for (uint32_t i = 0; i < count_; i++) {
        const Bin& bin = ring_[(head_ + i) % kCapacity];
        if (bin.tMs < windowStart || bin.tMs > nowMs) continue;
        if (out.count == 0) {
            out.t0Ms = static_cast<int32_t>(bin.tMs) - static_cast<int32_t>(startMs);
        }
        out.bytes[out.count++] = bin.b;
    }
}
