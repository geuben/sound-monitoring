#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

// Framework-agnostic, host-testable base64 encoder (standard alphabet, with
// '=' padding). Used to pack the uint8 event envelope into a JSON-safe string
// for the MQTT completion payload (ADR 0011).

inline std::string base64Encode(const uint8_t* data, size_t len) {
    static const char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t n = static_cast<uint32_t>(data[i]) << 16;
        int rem = static_cast<int>(len - i);
        if (rem > 1) n |= static_cast<uint32_t>(data[i + 1]) << 8;
        if (rem > 2) n |= static_cast<uint32_t>(data[i + 2]);

        out += kAlphabet[(n >> 18) & 0x3F];
        out += kAlphabet[(n >> 12) & 0x3F];
        out += (rem > 1) ? kAlphabet[(n >> 6) & 0x3F] : '=';
        out += (rem > 2) ? kAlphabet[n & 0x3F] : '=';
    }
    return out;
}
