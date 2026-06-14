#pragma once
#include <math.h>
#include <stdint.h>

// Framework-agnostic (no Arduino deps) so it can be unit-tested on the host.
//
// Compact 1-byte-per-sample codec for the event envelope (ADR 0011). dBA is
// stored as 0.5 dB steps over a 30..157.5 dB range: byte = round((dBA-30)*2),
// clamped to [0,255]. Decode is the exact inverse.

inline uint8_t envEncode(float dBA) {
    float steps = roundf((dBA - 30.0f) * 2.0f);
    if (steps < 0.0f) return 0;
    if (steps > 255.0f) return 255;
    return static_cast<uint8_t>(steps);
}

inline float envDecode(uint8_t b) {
    return 30.0f + b / 2.0f;
}
