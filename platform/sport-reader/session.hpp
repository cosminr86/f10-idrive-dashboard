// SPDX-License-Identifier: GPL-3.0-only
// page demand and the lifetime of a single outstanding read
#ifndef PLATFORM_SPORT_READER_SESSION_HPP
#define PLATFORM_SPORT_READER_SESSION_HPP

#include "platform/sport-reader/records.hpp"

namespace sport {

class Session {
public:
    Session() : metric_(kRpm), phase_(kReady), status_(kOk), received_(false), sending_(false),
                drop_(false), sample_(), reply_ms_(0), due_ms_(0), deadline_ms_(0), started_ms_(0) {}

    Status status() const { return status_; }
    Metric metric() const { return metric_; }
    bool queued() const { return phase_ == kQueued; }

    const Event& event() const { return event_; }

    void fail(Status status, const char* error) {
        if (status_ != kOk) return;
        event_.error = error;
        status_ = status;
    }

    bool check(long long now_ms) {
        if (now_ms < 0) fail(kLocal, "clock");
        if (phase_ != kReady && now_ms >= deadline_ms_ && (!received_ || sending_))
            fail(kExchange, sending_ ? "blocked-send" : "timeout");
        return status_ == kOk;
    }

    void restrictTo(unsigned mask) {
        if (mask > kAll) fail(kLocal, "bad-demand");
        if (mask & bit(metric_)) return;
        if (queued()) phase_ = kReady;
        if (phase_ == kReading) drop_ = true;
    }

    bool queue(unsigned mask, long long now_ms) {
        if (mask > kAll) fail(kLocal, "bad-demand");
        if (!check(now_ms) || !mask || phase_ != kReady || now_ms < due_ms_) return false;
        while (!(mask & bit(metric_))) metric_ = Metric((metric_ + 1) % kCount);
        phase_ = kQueued;
        event_ = Event();
        event_.id = did(metric_);
        received_ = false;
        deadline_ms_ = now_ms + kReplyMs;
        return true;
    }

    bool begin(unsigned mask, long long now_ms) {
        restrictTo(mask);
        if (!check(now_ms) || !queued()) return false;
        phase_ = kReading;
        started_ms_ = now_ms;
        sending_ = true;
        received_ = drop_ = false;
        deadline_ms_ = now_ms + kReplyMs;
        return true;
    }

    void sent(bool success, long long now_ms) {
        if (!check(now_ms)) return;
        if (!sending_ || !success) fail(kLink, "send");
        sending_ = false;
    }

    void receive(const uint8_t* p, size_t size, long long now_ms) {
        if (!check(now_ms)) return;
        if (phase_ != kReading || received_) { fail(kExchange, "unexpected-reply"); return; }
        switch (decode(metric_, p, size, sample_)) {
            case kValue:
                received_ = true;
                reply_ms_ = now_ms;
                event_.raw = sample_.raw;
                event_.bytes = metric_ == kCoolant ? 1 : 2;
                event_.value = sample_.value;
                event_.elapsed_ms = now_ms - started_ms_;
                return;
            case kPending: deadline_ms_ = started_ms_ + kPendingMs; return;
            case kRefused:
                event_.nrc = sample_.nrc;
                if (size != 5 && sample_.nrc && !drop_) {
                    event_.refused.started_ms = started_ms_;
                    event_.refused.mask = bit(metric_);
                }
                fail(kExchange, size == 5 ? "hu-nrc" : "ecu-nrc");
                return;
            case kRange: fail(kExchange, "out-of-range"); return;
            default: fail(kExchange, "bad-reply");
        }
    }

    // the tunnel has no transaction ID, so a failed session cannot accept another read
    bool take(Samples& out, long long now_ms) {
        if (!check(now_ms) || phase_ != kReading || sending_ || !received_) return false;
        if (!drop_) {
            out.time_ms[metric_] = reply_ms_;
            out.value[metric_] = sample_.value;
        }
        phase_ = kReady;
        due_ms_ = now_ms + kGapMs + 1;
        metric_ = Metric((metric_ + 1) % kCount);
        return !drop_;
    }

private:
    enum Phase { kReady, kQueued, kReading };
    Metric metric_;
    Phase phase_;
    Status status_;
    bool received_, sending_, drop_;
    Reading sample_;
    Event event_;
    long long reply_ms_, due_ms_, deadline_ms_, started_ms_;
};

}

#endif
