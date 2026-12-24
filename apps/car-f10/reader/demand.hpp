// SPDX-License-Identifier: GPL-3.0-only
// per-metric permission from the focused page
#ifndef APPS_CAR_F10_READER_DEMAND_HPP
#define APPS_CAR_F10_READER_DEMAND_HPP

#include "apps/car-f10/reader/metrics.hpp"
#include <string.h>

namespace sport {

static const unsigned kIdle = 0u, kAll = (1u << kCount) - 1u, kInvalid = kAll + 1u;
enum { kFreshMs = 500, kIdleMs = 10000 };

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

// "<ms> 250 <mask>\n": the mask is a decimal number without a leading zero
inline Demand parseWant(const char* line, size_t length) {
    if (!line || length < 8 || length > 44 || line[0] == '0' || line[length - 1] != '\n') return Demand(kInvalid);
    uint64_t stamp_ms = 0;
    size_t i = 0;
    while (i < length && line[i] >= '0' && line[i] <= '9') {
        const unsigned digit = unsigned(line[i++] - '0');
        if (stamp_ms > (~uint64_t(0) - digit) / 10) return Demand(kInvalid);
        stamp_ms = stamp_ms * 10 + digit;
    }
    const size_t tail = length - i;
    if (!stamp_ms || tail < 7 || tail > 15 || memcmp(line + i, " 250 ", 5)) return Demand(kInvalid);
    i += 5;
    if (line[i] == '0') return Demand(kInvalid);
    uint64_t bits = 0;
    for (; i < length - 1; ++i) {
        if (line[i] < '0' || line[i] > '9') return Demand(kInvalid);
        bits = bits * 10 + unsigned(line[i] - '0');
        if (bits > kAll) return Demand(kInvalid);
    }
    return bits && bits <= kAll ? Demand(unsigned(bits), stamp_ms) : Demand(kInvalid);
}

}

#endif
