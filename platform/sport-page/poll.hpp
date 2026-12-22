// SPDX-License-Identifier: GPL-3.0-only
// when to ask CDS for a value that sent no change event
#ifndef PLATFORM_SPORT_PAGE_POLL_HPP
#define PLATFORM_SPORT_PAGE_POLL_HPP
#include "platform/sport-page/measurements.hpp"

namespace sport_page {
class Poll {
public:
    Poll() : asked_(0), pending_(0), misses_(0), disabled_(false), stale_(false) {}

    bool due(uint64_t now, uint64_t received, unsigned quiet_ms) {
        const uint64_t latest = received > asked_ ? received : asked_;
        if (!now || pending_ || disabled_ || recent(now, latest, quiet_ms)) return false;
        if (misses_ && recent(now, asked_, retry_ms())) return false;
        asked_ = pending_ = now;
        return true;
    }

    // The car can go silent for a while, and a steady value sends no event when it comes back, so the page asks again.
    // A value that this car does not have is not asked for without end.
    bool expire(uint64_t now) {
        if (!pending_ || now < pending_ || now - pending_ < timeout_ms) return false;
        stale_ = true;
        disabled_ = ++misses_ >= max_misses;
        pending_ = 0;
        return true;
    }

    // the timer screen asks for a steady speed often enough to stay inside the timing gap
    static unsigned quiet(unsigned field, bool timer) {
        return field == coolant ? 2500 : field == speed && timer ? 300 : 1000;
    }

    // GET replies and changes share a delegate, so the first ambiguous callback only settles the request
    void blur() { if (pending_) stale_ = true; }
    bool answered() {
        const bool accept = !stale_;
        if (stale_) asked_ = 0;
        pending_ = 0;
        misses_ = 0;
        stale_ = disabled_ = false;
        return accept;
    }
    void refresh() { asked_ = 0; disabled_ = false; }
private:
    enum { timeout_ms = 5000, quick_tries = 3, max_shift = 4, max_misses = 12 };
    unsigned retry_ms() const {
        const unsigned shift = misses_ > quick_tries ? misses_ - quick_tries : 0;
        return unsigned(timeout_ms) << (shift < max_shift ? shift : unsigned(max_shift));
    }
    uint64_t asked_, pending_;
    unsigned misses_;
    bool disabled_, stale_;
};

struct Permission {
    uint64_t stamp;
    unsigned mask;

    bool narrow(const Sample* fields, uint64_t now) {
        const unsigned keep = recent(now, stamp, 500) ? mask & missing(fields, now) : 0;
        if (mask == keep) return false;
        mask = keep;
        return true;
    }

    int format(char* data, unsigned size) const {
        if (!mask || !stamp) return 0;
        return snprintf(data, size, "%llu 250 %u\n", (unsigned long long)stamp, mask);
    }
};
}
#endif
