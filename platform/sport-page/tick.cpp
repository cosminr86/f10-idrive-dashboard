// SPDX-License-Identifier: GPL-3.0-only
// arm diagnostics only after the HMI has accepted the first panel
#include "platform/sport-page/page.hpp"
#include "platform/sport-page/launch.hpp"
#include "platform/sport-page/measurements.hpp"

namespace sport_page {
namespace {
const unsigned reader_starts = 6, reader_retry_ms = 6500;
}

void Page::writePermission() {
    char line[40];
    const int size = permission_.format(line, sizeof line);
    if (size <= 0 || size >= int(sizeof line) || !publish(files.want, files.want_tmp, line, size)) {
        permission_.mask = 0;
        unlink(files.want);
    }
}

// Another page's reader may hold the tunnel for a while after its page closed, so the start repeats.
void Page::requestReader(uint64_t now, unsigned mask) {
    const bool running = alive(reader_);
    if (!running && reader_ > 1) {
        char line[128];
        if (readRecord(line)) refused_ |= refusedField(line, now, entered_);
        if (readerStarts_ >= reader_starts) note("diagnostic reader stopped, CDS only until next entry");
        reader_ = 0;
    }
    mask &= ~refused_;
    if (!running && readerStarts_ >= reader_starts) mask = 0;
    if (!mask && !permission_.mask) return;
    permission_.stamp = now;
    permission_.mask = mask;
    writePermission();
    if (!permission_.mask || running || (readerStarts_ && recent(now, readerAsked_, reader_retry_ms))) return;
    ++readerStarts_;
    readerAsked_ = now;
    reader_ = launch(files.reader);
    if (reader_ < 1) note("diagnostic reader unavailable");
}

bool Page::update(uint64_t now) {
    Sample did[5] = {};
    char line[128];
    if (permission_.mask && alive(reader_) && readRecord(line)) mergeRecord(line, did, now, entered_);
    SportData data = liveValues(samples_, did, now);
    data.valid &= readings_;
    if (did[speed].stamp && !recent(now, samples_[speed].stamp, 2200))
        screen_.speed(did[speed].stamp, did[speed].value, true);
    screen_.expire(now);
    unsigned target[max_images];
    screen_.select(data, target);
    if (!apply(target)) return false;
    if (!started_ || !shown_) return true;
    now = page_runtime::now_ms();
    if (!now) return false;
    // the proof runs from the first shown panel, so a drive with steady values still completes it
    if (!firstShown_) {
        firstShown_ = now;
        note("panel ready");
        if (screen_.program() && launch(screen_.program()) < 1) note("app program unavailable");
    }
    if (trial_ && firstShown_ && now - firstShown_ >= SPORT_DRAW_PROOF_MS) {
        trial_ = false;
        drawn_ = endDrawing(install_, true);
        note(drawn_ ? "image updates stable" : "image stability proof not written");
    }
    const unsigned mask = demandMask(samples_, now, firstQuery_);
    const unsigned wanted = (readings_ & (SPORT_RPM | SPORT_KMH)) | ((readings_ & (SPORT_COOLANT | SPORT_OIL)) >> 1);
    requestReader(now, mask & wanted);
    return true;
}

void Page::reportPause(uint64_t now) {
    const unsigned pause_ms = 1000;
    const uint64_t last = ticked_;
    ticked_ = now;
    if (!shown_ || !last || last < entered_ || now < last || now - last < pause_ms) return;
    char message[64];
    snprintf(message, sizeof message, "page loop stood still for %u ms", unsigned(now - last));
    note(message);
}

void Page::dispatch(unsigned slot) {
    pthread_mutex_lock(&lock_);
    queued_ &= ~slot;
    if (closing_ || !(live_ & slot)) {
        pthread_mutex_unlock(&lock_);
        return;
    }
    live_ = 0;
    ++timer_;
    uint64_t now = page_runtime::now_ms();
    reportPause(now);
    const bool entering = visitPending_;
    visitPending_ = false;
    if (entering) {
        startVisit(now);
        now = page_runtime::now_ms();
    }
    if (shown_ && started_ && (!now || !update(now))) fail("model update or clock failed");
    if (started_ && failed_ && hasImage_) blank();
    const bool retry = started_ && failed_ && hasImage_ && (timing_ || blankTries_ < 3);
    const unsigned delay_ms = retry && timing_ ? 150u << blankTries_ : 150;
    pending_ = !closing_ && (visitPending_ || shown_ || retry) && wakeup_.arm(delay_ms, ++timer_);
    if (visitPending_ && !pending_) {
        visitPending_ = false;
        fail("visit timer failed");
    }
    if (shown_ && started_ && !pending_) {
        fail("refresh timer failed");
        if (hasImage_) blank();
    }
    if (!shown_ && (!retry || !pending_)) finishDrawing();
    const bool query = shown_ && pending_ && started_ && !recent(now, created_, 3000);
    if (query && !firstQuery_) firstQuery_ = now;
    pthread_mutex_unlock(&lock_);
    if (query) subscribe();
    if (query) requestCurrent();
}
}
