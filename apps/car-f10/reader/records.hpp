// SPDX-License-Identifier: GPL-3.0-only
// per-metric output and bounded diagnostics
#ifndef APPS_CAR_F10_READER_RECORDS_HPP
#define APPS_CAR_F10_READER_RECORDS_HPP

#include "apps/car-f10/reader/demand.hpp"
#include "apps/car-f10/reader/sport-reader.h"
#include <stdio.h>

namespace sport {

#define CAR_DID_VERSION "C1 "

enum Status { kOk = 0, kUsage = 2, kLink = 3, kRegistry = 4, kExchange = 5, kLocal = 6, kLocked = 7 };
enum { kGapMs = 250, kReplyMs = 2000, kPendingMs = 5000, kAgeLimitMs = 99999999 };

struct Refusal {
    long long started_ms;
    unsigned mask;

    Refusal() : started_ms(0), mask(0) {}

    int format(char* data, size_t capacity) const {
        return snprintf(data, capacity, CAR_DID_VERSION "refused %lld %u\n", started_ms, mask);
    }
};

struct Event {
    Refusal refused;
    unsigned id, raw, bytes, nrc, step;
    int value;
    long long elapsed_ms;
    const char* error;
    // the last optional read that was put aside: how often, which identifier, which refusal and why
    unsigned skips, skip_id, skip_nrc;
    const char* skip_why;
    Event() : id(0), raw(0), bytes(0), nrc(0), step(0), value(0), elapsed_ms(0), error(NULL),
              skips(0), skip_id(0), skip_nrc(0), skip_why(NULL) {}
};

struct Samples {
    long long time_ms[kCount];
    int value[kCount];

    Samples() : time_ms(), value() {}

    bool retain(unsigned mask) {
        bool changed = false;
        for (int i = 0; i < kCount; ++i) {
            if (!(mask & bit(Metric(i))) && time_ms[i]) {
                time_ms[i] = 0;
                value[i] = 0;
                changed = true;
            }
        }
        return changed;
    }

    // "C1 <time of the newest> " and then per metric the age of its value in ms (-1 when it has none) and the value
    int format(char* data, size_t capacity) const {
        long long newest = 0;
        for (int i = 0; i < kCount; ++i) if (time_ms[i] > newest) newest = time_ms[i];
        int n = snprintf(data, capacity, CAR_DID_VERSION "%lld", newest);
        for (int i = 0; i < kCount && n > 0 && size_t(n) < capacity; ++i) {
            long long age = time_ms[i] ? newest - time_ms[i] : -1;
            if (age > kAgeLimitMs) age = kAgeLimitMs;
            const int m = snprintf(data + n, capacity - size_t(n), " %lld %d", age, time_ms[i] ? value[i] : 0);
            if (m < 0) return -1;
            n += m;
        }
        if (n <= 0 || size_t(n) + 2 > capacity) return -1;
        data[n++] = '\n';
        data[n] = 0;
        return n;
    }
};

class Diagnostics {
public:
    Diagnostics() : reported_(0), skips_(0) {}

    void log(FILE* stream, const Event& event, Status status, long long now_ms) {
        if (event.skips != skips_) {
            skips_ = event.skips;
            fprintf(stream, "%lld.%03lld nbt_sport skip did=%04X nrc=%02X why=%s count=%u\n", now_ms / 1000, now_ms % 1000, event.skip_id, event.skip_nrc,
                    event.skip_why ? event.skip_why : "unknown", event.skips);
        }
        if (status != kOk) {
            fprintf(stream, "%lld.%03lld nbt_sport status=%d did=%04X step=%u error=%s nrc=%02X\n", now_ms / 1000, now_ms % 1000,
                    int(status), event.id, event.step, event.error ? event.error : "unknown", event.nrc);
            return;
        }
        if (!event.bytes) return;
        for (int i = 0; i < kCount; ++i) {
            const unsigned flag = bit(Metric(i));
            if (event.id != did(Metric(i)) || (reported_ & flag)) continue;
            fprintf(stream, "%lld.%03lld nbt_sport did=%04X bytes=%u raw=%u value=%d reply_ms=%lld\n", now_ms / 1000, now_ms % 1000,
                    event.id, event.bytes, event.raw, event.value, event.elapsed_ms);
            reported_ |= flag;
        }
    }

private:
    unsigned reported_, skips_;
};

}

#endif
