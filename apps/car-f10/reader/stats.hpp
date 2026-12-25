// SPDX-License-Identifier: GPL-3.0-only
// what the reader did in the last window: how many reads of each metric, how long they took, how old each value is.
// One line every 30 s in the reader log, so that a gap on the screen can be explained afterwards.
#ifndef APPS_CAR_F10_READER_STATS_HPP
#define APPS_CAR_F10_READER_STATS_HPP

#include "apps/car-f10/reader/records.hpp"
#include <stdio.h>

namespace sport {

inline const char* metricName(unsigned metric) {
    static const char* const names[] = {
        "soot", "km", "exhaust", "pressure", "tyre0", "tyre1", "tyre2", "tyre3", "gearbox", "gear",
        "ash", "rpm", "map", "ambient", "intake", "charge", "rail", "speed", "torque", "air", "pedal", "oilp", "fuel"
    };
    return metric < unsigned(kCount) ? names[metric] : "?";
}

// "<seconds>.<ms> " in front of a line: the same clock (since the head unit started) as the page log, so the two can be merged
inline void stamp(FILE* stream, long long now_ms) {
    fprintf(stream, "%lld.%03lld ", now_ms / 1000, now_ms % 1000);
}

class Stats {
public:
    enum { kWindowMs = 30000 };
    Stats() : window_ms_(0) { clear(); }

    void begin(long long now_ms) { window_ms_ = now_ms; }
    bool due(long long now_ms) const { return window_ms_ && now_ms - window_ms_ >= kWindowMs; }

    void read(unsigned metric, long long reply_ms) {
        if (metric >= unsigned(kCount)) return;
        ++reads_[metric];
        sum_[metric] += reply_ms;
        if (reply_ms > max_[metric]) max_[metric] = reply_ms;
    }

    // "stats window=30s soot:reads/avg ms/max ms/age ms ..." for the metrics that were wanted or read
    int format(char* data, size_t capacity, long long now_ms, const Samples& samples, unsigned mask) const {
        int n = snprintf(data, capacity, "nbt_sport stats window=%llds", (now_ms - window_ms_ + 500) / 1000);
        for (unsigned m = 0; m < unsigned(kCount) && n > 0 && size_t(n) < capacity; ++m) {
            if (!(mask & bit(Metric(m))) && !reads_[m]) continue;
            const long long age = samples.time_ms[m] ? now_ms - samples.time_ms[m] : -1;
            const int k = snprintf(data + n, capacity - size_t(n), " %s:%u/%lld/%lld/%lld", metricName(m), reads_[m],
                                   reads_[m] ? sum_[m] / reads_[m] : 0LL, max_[m], age);
            if (k < 0) return -1;
            n += k;
        }
        return n > 0 && size_t(n) < capacity ? n : -1;
    }

    void restart(long long now_ms) { window_ms_ = now_ms; clear(); }

private:
    void clear() {
        for (int i = 0; i < kCount; ++i) reads_[i] = 0, sum_[i] = max_[i] = 0;
    }
    long long window_ms_;
    unsigned reads_[kCount];
    long long sum_[kCount], max_[kCount];
};

}

#endif
