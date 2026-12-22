// SPDX-License-Identifier: GPL-3.0-only
// fixed read list and MEVD172 reply formats; these DIDs are known for the N55 (MEVD17.2) only
#ifndef PLATFORM_SPORT_READER_METRICS_HPP
#define PLATFORM_SPORT_READER_METRICS_HPP

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace sport {

enum Metric { kRpm, kSpeed, kCoolant, kOil, kCount };
enum Result { kBad, kPending, kRefused, kRange, kValue };

inline unsigned did(Metric metric) {
    switch (metric) {
        case kRpm: return 0x4807;
        case kSpeed: return 0x4AB1;
        case kCoolant: return 0x4300;
        case kOil: return 0x4402;
        default: return 0;
    }
}

inline std::vector<uint8_t> request(Metric metric) {
    const unsigned id = did(metric);
    if (!id) return std::vector<uint8_t>();
    const uint8_t bytes[] = {0x63, 0xF0, 0x31, 0x01, 0x0F, 0x0B, 0x12, 0, 3,
                             0x22, uint8_t(id >> 8), uint8_t(id)};
    return std::vector<uint8_t>(bytes, bytes + sizeof bytes);
}

inline unsigned be16(const uint8_t* p) { return (unsigned(p[0]) << 8) | p[1]; }

inline int scaled(Metric metric, int raw) {
    if (metric == kRpm) return (raw + 2) / 4;
    if (metric == kSpeed) return (raw + 64) / 128;
    const int quarters = raw * 3 - 192;
    return quarters < 0 ? -((-quarters + 2) / 4) : (quarters + 2) / 4;
}

struct Reading {
    int value;
    unsigned raw, nrc;
    Reading() : value(0), raw(0), nrc(0) {}
};

inline bool plausible(Metric metric, int value) {
    if (metric == kRpm) return value >= 0 && value <= 9000;
    if (metric == kSpeed) return value >= 0 && value <= 400;
    return value >= -40 && value <= 200;
}

inline Result negativeReply(unsigned code, Reading& out) {
    out.nrc = code;
    return code == 0x78 ? kPending : kRefused;
}

inline Result decode(Metric metric, const uint8_t* p, size_t size, Reading& out) {
    out = Reading();
    if (!did(metric) || !p || size < 5 || be16(p) != 0xF063) return kBad;
    if (size == 5 && p[2] == 0x7F && p[3] == 0x31) return negativeReply(p[4], out);
    if (size < 12 || p[2] != 0x71 || p[3] != 1 || be16(p + 4) != 0x0F0B || p[6] != 0x12) return kBad;
    const unsigned count = be16(p + 7);
    if (size - 9 != count) return kBad;
    const uint8_t* uds = p + 9;
    if (count == 3 && uds[0] == 0x7F && uds[1] == 0x22) return negativeReply(uds[2], out);
    if (count != (metric == kCoolant ? 4u : 5u) || uds[0] != 0x62 || be16(uds + 1) != did(metric)) return kBad;
    out.raw = metric == kCoolant ? uds[3] : be16(uds + 3);
    out.value = scaled(metric, int(out.raw));
    return plausible(metric, out.value) ? kValue : kRange;
}

}

#endif
