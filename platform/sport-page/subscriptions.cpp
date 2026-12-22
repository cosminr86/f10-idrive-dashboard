// SPDX-License-Identifier: GPL-3.0-only
// BMW's vehicle properties: change events, and a question for a value that stays quiet
#include "platform/sport-page/page.hpp"
#include "platform/sport-page/cds.hpp"
#include "platform/sport-page/measurements.hpp"

namespace sport_page {
namespace {
const unsigned fields[] = {SPORT_RPM, SPORT_KMH, SPORT_NM, SPORT_COOLANT | SPORT_OIL};
const char* const first[] = {"CDS rpm", "CDS speed", "CDS torque", "CDS coolant", "CDS oil"};
}

void Page::configure() {
    const char* const property[] = {"engine.RPMSpeed", "driving.speedActual", "engine.torque", "engine.temperature"};
    for (unsigned i = 0; i < builtins; ++i) {
        if (!(readings_ & fields[i])) continue;
        const Feed spec = {property[i], i == coolant ? 1000u : 200u, Poll::quiet(i, timing_), false};
        routes_[i].feed = spec;
    }
    while (routeCount_ < capacity) {
        const Feed* spec = screen_.feed(routeCount_ - builtins);
        if (!spec || !spec->property) break;
        routes_[routeCount_++].feed = *spec;
    }
    for (unsigned i = 0; i < routeCount_; ++i) {
        routes_[i].page = this;
        routes_[i].index = i;
    }
}

void Page::reportSilence() {
    if (!started_ || routeCount_ == builtins || !entered_) return;
    const uint64_t now = page_runtime::now_ms();
    if (now < entered_ || now - entered_ < 10000) return;
    for (unsigned i = builtins; i < routeCount_; ++i) {
        Subscription& route = routes_[i];
        if (route.received_ms || route.silent) continue;
        char message[159];
        snprintf(message, sizeof message, "CDS %s silent", route.feed.property);
        note(message);
        route.silent = true;
    }
}

// Subscribing stores the handler before the request leaves, so a later GET finds it in place.
void Page::subscribe() {
    pthread_mutex_lock(&cds_lock_);
    pthread_mutex_lock(&lock_);
    const bool add = !subscribed_ && !closing_;
    pthread_mutex_unlock(&lock_);
    for (unsigned i = 0; add && i < routeCount_; ++i) {
        const Feed& spec = routes_[i].feed;
        if (!spec.property) continue;
        bmw::BasicString<char> name(spec.property);
        bmw::CdsDelegate handler = {&routes_[i], receive};
        cdsAddPropertyChangedEventHandler(name, spec.interval_ms, handler);
    }
    if (add) note("CDS subscribed");
    if (add) subscribed_ = true;
    pthread_mutex_unlock(&cds_lock_);
}

void Page::expireGet(unsigned index, uint64_t now) {
    if (!routes_[index].poll.expire(now)) return;
    char message[96];
    snprintf(message, sizeof message, "CDS GET timed out for %s", routes_[index].feed.property);
    note(message);
}

// A gap with no "page loop" line beside it is a silent car, not a page that stood still.
void Page::reportGap(Subscription& route, uint64_t now) {
    const unsigned gap_ms = 4000;
    const uint64_t last = route.heard_ms;
    route.heard_ms = now;
    if (!shown_ || !last || last < entered_ || now < last || now - last < gap_ms) return;
    char message[96];
    snprintf(message, sizeof message, "CDS %s back after %u ms", route.feed.property, unsigned(now - last));
    note(message);
}

// mark the get under the lock because the handler may run before the request returns
void Page::requestCurrent() {
    pthread_mutex_lock(&cds_lock_);
    for (unsigned i = 0; subscribed_ && i < routeCount_; ++i) {
        const Feed& spec = routes_[i].feed;
        if (!spec.property) continue;
        pthread_mutex_lock(&lock_);
        const uint64_t now = page_runtime::now_ms();
        expireGet(i, now);
        const uint64_t stamp = i < builtins ? samples_[i].stamp : routes_[i].received_ms;
        const bool ask = shown_ && started_ && !failed_ && !closing_ &&
                         routes_[i].poll.due(now, stamp, spec.quiet_ms);
        pthread_mutex_unlock(&lock_);
        if (ask) {
            bmw::BasicString<char> name(spec.property);
            bmw::CdsDelegate handler = {&routes_[i], receive};
            cdsGetPropertyAsync(name, handler);
        }
    }
    pthread_mutex_unlock(&cds_lock_);
}

bool Page::receive(void* object, const bmw::BasicString<unsigned short>& value) {
    Subscription& route = *static_cast<Subscription*>(object);
    Page& p = *route.page;
    const unsigned short* src = value.data();
    char text[160];
    unsigned used = 0;
    while (src && used < sizeof text - 1 && src[used] && src[used] < 128) {
        text[used] = char(src[used]);
        ++used;
    }
    text[used] = 0;
    const bool complete = src && !src[used];
    pthread_mutex_lock(&p.lock_);
    unsigned notify = 0;
    const uint64_t now = page_runtime::now_ms();
    if (!p.closing_ || route.index < builtins) p.expireGet(route.index, now);
    if (!p.closing_) p.reportGap(route, now);
    const bool fresh = route.poll.answered();
    const bool accept = fresh && now && p.shown_ && p.started_ && !p.closing_ && !p.failed_;
    if (accept && route.index >= builtins) {
        route.received_ms = now;
        p.screen_.deliver(route.index - builtins, complete ? text : 0, now);
        if (complete && route.feed.log_text && !route.logged) {
            char message[159];
            snprintf(message, sizeof message, "CDS %s %.120s", route.feed.property, text);
            note(message);
            route.logged = true;
        }
    } else if (accept) {
        cds::accept(Field(route.index), complete ? text : 0, p.samples_, now);
        if (route.index == speed)
            p.screen_.speed(now, p.samples_[speed].value, p.samples_[speed].stamp != 0);
        notify = display(p.samples_, now).valid & p.readings_ & ~p.seen_;
        if (route.index == rpm && p.samples_[rpm].stamp && p.samples_[rpm].value > 0) notify |= 32 & ~p.seen_;
        p.seen_ |= notify;
        if (p.permission_.narrow(p.samples_, now)) p.writePermission();
    }
    pthread_mutex_unlock(&p.lock_);
    for (unsigned i = 0; i < 5; ++i) if (notify & (1u << i)) note(first[i]);
    if (notify & 32) note("CDS positive rpm");
    return true;
}
}
