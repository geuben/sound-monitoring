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
