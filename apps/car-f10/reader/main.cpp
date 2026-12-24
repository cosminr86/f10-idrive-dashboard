// SPDX-License-Identifier: GPL-3.0-only
// the car page's metric reader process
#include "apps/car-f10/reader/files.hpp"
#include "apps/car-f10/reader/stats.hpp"
#include "apps/car-f10/reader/transport.hpp"

namespace sport {
namespace {

volatile sig_atomic_t stopping = 0;

void stop(int) { stopping = 1; }

bool setup() {
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = &stop;
    if (sigemptyset(&action.sa_mask) || sigaction(SIGTERM, &action, NULL) || sigaction(SIGINT, &action, NULL) ||
        signal(SIGPIPE, SIG_IGN) == SIG_ERR) return false;
    const int sink = open("/dev/null", O_WRONLY);
    if (sink < 0) return false;
    const bool ok = dup2(sink, STDOUT_FILENO) >= 0;
    if (sink != STDOUT_FILENO) close(sink);
    return ok;
}

Status run(Transport& tunnel, Refusal& refused) {
    long long wanted_ms = nowMs();
    if (wanted_ms < 0) return kLocal;
    Samples samples;
    Diagnostics diagnostics;
    Stats stats;
    long long seen[kCount] = {};
    unsigned lastMask = 0;
    bool started = false, active = false;
    while (!stopping) {
        const Demand state = demand();
        const long long now_ms = nowMs();
        const unsigned mask = state.at(now_ms);
        if (mask == kInvalid || now_ms < wanted_ms) {
            stamp(stderr, now_ms);
            fprintf(stderr, "nbt_sport invalid demand or clock\n");
            return kLocal;
        }
        const bool want = mask != kIdle;
        if (want) {
            wanted_ms = now_ms;
            if (!started && !tunnel.start(&stopping)) return kLink;
            started = true;
            if (mask != lastMask) {   // what the page asks for, when it changes
                lastMask = mask;
                stamp(stderr, now_ms);
                fprintf(stderr, "nbt_sport demand mask=%u\n", mask);
                stats.restart(now_ms);
            }
        } else if (active) {
            samples = Samples();
            if (!clearSamples()) return kLocal;
        }
        active = want;
        if (started) {
            Event event;
            bool updated;
            const bool trimmed = samples.retain(mask);
            const Status status = tunnel.poll(mask, samples, updated, event);
            diagnostics.log(stderr, event, status, now_ms);   // each read is reported once, refusals when they come
            if (updated)
                for (unsigned i = 0; i < unsigned(kCount); ++i)
                    if (samples.time_ms[i] && samples.time_ms[i] != seen[i]) {
                        seen[i] = samples.time_ms[i];
                        stats.read(i, event.elapsed_ms);
                    }
            if (want && stats.due(now_ms)) {   // one line every 30 s: reads, reply times and age of each value
                char line[768];
                if (stats.format(line, sizeof line, now_ms, samples, mask) > 0) {
                    stamp(stderr, now_ms);
                    fprintf(stderr, "%s\n", line);
                }
                stats.restart(now_ms);
            }
            if (status != kOk) {
                refused = event.refused;
                return status;
            }
            if (want && (trimmed || updated) && !publish(samples)) return kLocal;
        }
        if (!want && now_ms - wanted_ms >= kIdleMs) return kOk;
        usleep(want ? 10000 : 25000);
    }
    return kOk;
}

}
}

int main(int argc, char**) {
    using namespace sport;
    if (argc != 1) return kUsage;
    if (!setup()) return kLocal;
    if (!lockReader()) { stamp(stderr, nowMs()); fprintf(stderr, "nbt_sport reader lock unavailable\n"); return kLocked; }
    stamp(stderr, nowMs());
    fprintf(stderr, "nbt_sport start pid=%d\n", int(getpid()));
    static Transport tunnel;
    Refusal refused;
    Status status = clearSamples() ? run(tunnel, refused) : kLocal;
    stopping = 1;
    if (!refused.mask || !publish(refused)) {
        if (!clearSamples() || refused.mask) status = kLocal;
    }
    stamp(stderr, nowMs());
    fprintf(stderr, "nbt_sport exit=%d\n", int(status));
    // DSI retains callbacks until process exit
    _exit(status);
}
