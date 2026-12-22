// SPDX-License-Identifier: GPL-3.0-only
// per-metric permission from the focused page
#ifndef PLATFORM_SPORT_READER_DEMAND_HPP
#define PLATFORM_SPORT_READER_DEMAND_HPP

#include "platform/sport-reader/metrics.hpp"
#include <string.h>

namespace sport {

enum { kIdle = 0, kAll = 15, kInvalid = 16, kFreshMs = 500, kIdleMs = 10000 };

inline unsigned bit(Metric metric) { return 1u << unsigned(metric); }

struct Demand {
    uint64_t stamp_ms;
    unsigned mask;

    explicit Demand(unsigned bits = kIdle, uint64_t ms = 0) : stamp_ms(ms), mask(bits) {}

    unsigned at(long long now_ms) const {
        if (now_ms < 0 || mask > kAll || stamp_ms > uint64_t(now_ms)) return kInvalid;
        return uint64_t(now_ms) - stamp_ms < kFreshMs ? mask : 0u;
    }
};

inline Demand parseWant(const char* line, size_t length) {
    if (!line || length < 8 || length > 28 || line[0] == '0' || line[length - 1] != '\n') return Demand(kInvalid);
    uint64_t stamp_ms = 0;
    size_t i = 0;
    while (i < length && line[i] >= '0' && line[i] <= '9') {
        const unsigned digit = unsigned(line[i++] - '0');
        if (stamp_ms > (~uint64_t(0) - digit) / 10) return Demand(kInvalid);
        stamp_ms = stamp_ms * 10 + digit;
    }
    const size_t tail = length - i;
    if (!stamp_ms || (tail != 7 && tail != 8) || memcmp(line + i, " 250 ", 5)) return Demand(kInvalid);
    i += 5;
    if (line[i] == '0') return Demand(kInvalid);
    unsigned bits = 0;
    for (; i < length - 1; ++i) {
        if (line[i] < '0' || line[i] > '9') return Demand(kInvalid);
        bits = bits * 10 + unsigned(line[i] - '0');
    }
    return bits && bits <= kAll ? Demand(bits, stamp_ms) : Demand(kInvalid);
}

}

#endif
