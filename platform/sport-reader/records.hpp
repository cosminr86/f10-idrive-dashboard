// SPDX-License-Identifier: GPL-3.0-only
// per-metric output and bounded diagnostics
#ifndef PLATFORM_SPORT_READER_RECORDS_HPP
#define PLATFORM_SPORT_READER_RECORDS_HPP

#include "platform/sport-reader/demand.hpp"
#include "platform/sport-reader/sport-reader.h"

namespace sport {

enum Status { kOk = 0, kUsage = 2, kLink = 3, kRegistry = 4, kExchange = 5, kLocal = 6, kLocked = 7 };
enum { kGapMs = 250, kReplyMs = 2000, kPendingMs = 5000 };

struct Refusal {
    long long started_ms;
    unsigned mask;

    Refusal() : started_ms(0), mask(0) {}

    int format(char* data, size_t capacity) const {
        return snprintf(data, capacity, SPORT_DID_VERSION "refused %lld %u\n", started_ms, mask);
    }
};

struct Event {
    Refusal refused;
    unsigned id, raw, bytes, nrc;
    int value;
    long long elapsed_ms;
    const char* error;
    Event() : id(0), raw(0), bytes(0), nrc(0), value(0), elapsed_ms(0), error(NULL) {}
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

    int format(char* data, size_t capacity) const {
        return snprintf(data, capacity, SPORT_DID_VERSION "%lld %d %lld %d %lld %d %lld %d\n",
                        time_ms[kRpm], value[kRpm], time_ms[kSpeed], value[kSpeed],
                        time_ms[kCoolant], value[kCoolant], time_ms[kOil], value[kOil]);
    }
};

class Diagnostics {
public:
    Diagnostics() : reported_(0) {}

    void log(FILE* stream, const Event& event, Status status) {
        if (status != kOk) {
            fprintf(stream, "nbt_sport status=%d did=%04X error=%s nrc=%02X\n",
                    int(status), event.id, event.error ? event.error : "unknown", event.nrc);
            return;
        }
        if (!event.bytes) return;
        for (int i = 0; i < kCount; ++i) {
            const unsigned flag = bit(Metric(i));
            if (event.id != did(Metric(i)) || (reported_ & flag)) continue;
            fprintf(stream, "nbt_sport did=%04X bytes=%u raw=%u value=%d reply_ms=%lld\n",
                    event.id, event.bytes, event.raw, event.value, event.elapsed_ms);
            reported_ |= flag;
        }
    }

private:
    unsigned reported_;
};

}

#endif
