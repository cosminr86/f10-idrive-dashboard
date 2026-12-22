// SPDX-License-Identifier: GPL-3.0-only
// one reader thread sends on the registered tunnel while the main thread watches the deadline
#include "apps/car-f10/reader/transport.hpp"
#include "apps/car-f10/reader/files.hpp"
#include "apps/car-f10/reader/route.hpp"

namespace sport {
namespace most = nbt::most;

Transport::Transport() : stop_(NULL), target_(0), device_(0), up_(false), due_ms_(0) {}

bool Transport::start(const volatile sig_atomic_t* stop) {
    stop_ = stop;
    const long long now_ms = nowMs();
    due_ms_ = now_ms + 5000;
    pthread_t sender;
    return now_ms >= 0 && !pthread_mutex_init(&lock_, NULL) && !pthread_cond_init(&wake_, NULL) &&
           most_.setInfoTap(&registry, this) && most_.addDevCtrl(kKey) && most_.addLinkListener(&link, this) &&
           most_.addRoute(kBlock, kInst, kFunction, most::kAny, &receive, this) &&
           pthread_create(&sender, NULL, &worker, this) == 0;
}

void Transport::registry(uint32_t id, const uint8_t* bytes, uint32_t size, void* self) {
    if (id != most::kAttrRegistry) return;
    Transport& t = *static_cast<Transport*>(self);
    Guard guard(t.lock_);
    if (!registryTarget(bytes, size, t.target_)) t.session_.fail(kRegistry, "registry-change");
}

void Transport::link(most::LinkState state, void* self) {
    Transport& t = *static_cast<Transport*>(self);
    Guard guard(t.lock_);
    if (state == most::kRegistering && !t.up_) return;
    if (state != most::kUp || t.up_) { t.session_.fail(kLink, "link-state"); return; }
    t.up_ = true;
    t.device_ = t.most_.deviceId();
    if (!t.device_) t.session_.fail(kLink, "device");
    t.due_ms_ = nowMs() + 3000;
}

void Transport::receive(const most::View& frame, void* self) {
    Transport& t = *static_cast<Transport*>(self);
    Guard guard(t.lock_);
    if (t.device_ && frame.dst && frame.dst != t.device_) return;
    if (!matches(frame, t.target_, t.device_)) t.session_.fail(kExchange, "route");
    else t.session_.receive(frame.data, frame.len, nowMs());
    if (t.session_.queued()) pthread_cond_signal(&t.wake_);  // next step of the same read
}

Status Transport::poll(unsigned mask, Samples& samples, bool& updated, Event& event) {
    Guard guard(lock_);
    const long long now_ms = nowMs();
    updated = false;
    session_.restrictTo(mask);
    if (session_.check(now_ms)) {
        if (!up_ || !target_) {
            if (now_ms >= due_ms_) session_.fail(up_ ? kRegistry : kLink, up_ ? "no-tunnel" : "no-link");
        } else {
            if (most_.state() != most::kUp || most_.deviceId() != device_) session_.fail(kLink, "link-lost");
            updated = session_.take(samples, now_ms);
            if (session_.queue(mask, now_ms)) pthread_cond_signal(&wake_);
        }
    }
    event = session_.event();
    return session_.status();
}

void* Transport::worker(void* self) {
    Transport& t = *static_cast<Transport*>(self);
    if (!t.most_.start("NBTPROJ_DIAG")) {
        Guard guard(t.lock_);
        t.session_.fail(kLink, "registration");
        return NULL;
    }
    while (t.send()) {}
    return NULL;
}

bool Transport::send() {
    most::Msg msg;
    {
        Guard guard(lock_);
        while (session_.status() == kOk && !session_.queued()) pthread_cond_wait(&wake_, &lock_);
        if (*stop_ || session_.status() != kOk) return false;
        msg.src = 0; msg.dst = target_; msg.inst = kInst; msg.fblock = kBlock; msg.fkt = kFunction;
        msg.txType = 0; msg.opType = 0; msg.varTag = 1; msg.varVal = 0; msg.hdrTag = 0xFFFF;
        msg.data = request(session_.metric(), session_.step());
        if (!target_ || msg.data.empty() || most_.state() != most::kUp || most_.deviceId() != device_)
            session_.fail(kLink, "route-invalid");
        const Demand permission = demand();
        const long long now_ms = nowMs();
        if (*stop_) return false;
        if (!session_.begin(permission.at(now_ms), now_ms)) return session_.status() == kOk;
    }
    // DSI send can block even after the response callback
    const bool success = most_.send(msg);
    Guard guard(lock_);
    session_.sent(success, nowMs());
    return session_.status() == kOk;
}

}
