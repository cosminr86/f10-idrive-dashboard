// SPDX-License-Identifier: GPL-3.0-only
// page demand and the lifetime of a single outstanding read
#ifndef APPS_CAR_F10_READER_SESSION_HPP
#define APPS_CAR_F10_READER_SESSION_HPP

#include "apps/car-f10/reader/records.hpp"

namespace sport {

class Session {
public:
    Session() : metric_(kSoot), step_(0), phase_(kReady), status_(kOk), received_(false), sending_(false),
                drop_(false), sample_(), reply_ms_(0), due_ms_(0), deadline_ms_(0), started_ms_(0),
                skips_(0), skip_id_(0), skip_nrc_(0), skip_why_(NULL) {
        for (int i = 0; i < kCount; ++i) ready_ms_[i] = 0, failures_[i] = 0, got_[i] = false;
    }

    Status status() const { return status_; }
    Metric metric() const { return metric_; }
    unsigned step() const { return step_; }
    bool queued() const { return phase_ == kQueued; }

    Event event() const {
        Event copy = event_;
        copy.skips = skips_;
        copy.skip_id = skip_id_;
        copy.skip_nrc = skip_nrc_;
        copy.skip_why = skip_why_;
        return copy;
    }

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
        // the gear goes first whenever it is due (a DDE read in progress is never cut: its three steps belong together);
        // otherwise the wanted metric that is the most overdue goes first (a read put aside or just done waits for its
        // time); among equals the turn goes round
        unsigned best = unsigned(kCount);
        if ((mask & bit(kGear)) && now_ms >= ready_ms_[kGear]) best = unsigned(kGear);
        else for (unsigned k = 0; k < unsigned(kCount); ++k) {
            const unsigned m = (unsigned(metric_) + k) % kCount;
            if (!(mask & bit(Metric(m))) || now_ms < ready_ms_[m]) continue;
            if (best == unsigned(kCount) || ready_ms_[m] < ready_ms_[best]) best = m;
        }
        if (best == unsigned(kCount)) return false;
        metric_ = Metric(best);
        phase_ = kQueued;
        step_ = 0;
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
        if (!step_) started_ms_ = now_ms;
        event_.step = step_;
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
        switch (decode(metric_, step_, p, size, sample_)) {
            case kAck:
                deadline_ms_ = now_ms + kReplyMs;
                if (drop_) {  // nobody wants this metric any more: stop after the step in flight
                    drop_ = false;
                    phase_ = kReady;
                    due_ms_ = now_ms + kGapMs + 1;
                    metric_ = Metric((metric_ + 1) % kCount);
                } else {
                    ++step_;
                    phase_ = kQueued;
                }
                return;
            case kValue:
                received_ = true;
                reply_ms_ = now_ms;
                failures_[metric_] = 0;
                event_.raw = sample_.raw;
                event_.bytes = sample_.bytes;
                event_.value = sample_.value;
                event_.elapsed_ms = now_ms - started_ms_;
                return;
            case kPending: deadline_ms_ = started_ms_ + kPendingMs; return;
            case kSkip: {
                // never a value and the identifier is not known there (or the head unit cannot ask that address):
                // try the next one of extra-ids.cfg at the next turn of this metric
                const Metric asked = metric_;
                const bool unknown = !got_[asked] && sample_.nrc && (size == 5 || sample_.nrc == 0x31);
                putAside(now_ms);
                if (unknown) nextSource(asked);
                return;
            }
            case kRefused:
                event_.nrc = sample_.nrc;
                if (size != 5 && sample_.nrc && !drop_) {
                    event_.refused.started_ms = started_ms_;
                    event_.refused.mask = bit(metric_);
                }
                fail(kExchange, size == 5 ? "hu-nrc" : "ecu-nrc");
                return;
            case kRange: fail(kExchange, "out-of-range"); return;
            default:
                if (optional(metric_)) { sample_.nrc = 0; putAside(now_ms); return; }
                fail(kExchange, "bad-reply");
        }
    }

    // the tunnel has no transaction ID, so a failed session cannot accept another read
    bool take(Samples& out, long long now_ms) {
        if (!check(now_ms) || phase_ != kReading || sending_ || !received_) return false;
        if (!drop_) {
            out.time_ms[metric_] = reply_ms_;
            out.value[metric_] = sample_.value;
            got_[metric_] = true;
            ready_ms_[metric_] = reply_ms_ + period(metric_);
        }
        phase_ = kReady;
        due_ms_ = now_ms + kGapMs + 1;
        metric_ = Metric((metric_ + 1) % kCount);
        return !drop_;
    }

private:
    enum Phase { kReady, kQueued, kReading };

    // a reply that did arrive but holds nothing to show (refusal, no value yet): the unit answers, so the next
    // read is safe. This metric rests 5 s, then longer while it keeps failing (15 s, 1 min, 2 min, 5 min); the page
    // keeps showing the last value meanwhile
    void putAside(long long now_ms) {
        static const long long rest_ms[] = {5000, 15000, 60000, 120000, 300000};
        const unsigned level = failures_[metric_] < 4 ? failures_[metric_] : 4;
        ++failures_[metric_];
        // a wheel with no value yet is asked again after 30 s at the latest: its sensor transmits when the car moves, and
        // the pressure should not stay a dash for minutes after that
        const bool new_wheel = metric_ >= kTyre0 && metric_ <= kTyre3 && !got_[metric_];
        ready_ms_[metric_] = now_ms + (new_wheel && rest_ms[level] > 30000 ? 30000 : rest_ms[level]);
        ++skips_;
        skip_id_ = did(metric_);
        skip_nrc_ = sample_.nrc;
        skip_why_ = sample_.nrc ? "refused" : "no-value";
        drop_ = false;
        phase_ = kReady;
        due_ms_ = now_ms + kGapMs + 1;
        metric_ = Metric((metric_ + 1) % kCount);
    }

    Metric metric_;
    unsigned step_;
    Phase phase_;
    Status status_;
    bool received_, sending_, drop_;
    Reading sample_;
    Event event_;
    long long reply_ms_, due_ms_, deadline_ms_, started_ms_;
    long long ready_ms_[kCount];
    unsigned failures_[kCount];
    bool got_[kCount];
    unsigned skips_, skip_id_, skip_nrc_;
    const char* skip_why_;
};

}

#endif
