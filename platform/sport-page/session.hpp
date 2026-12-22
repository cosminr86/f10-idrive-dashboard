// SPDX-License-Identifier: GPL-3.0-only
// guards the app's start and the first time its panel is drawn
#ifndef PLATFORM_SPORT_PAGE_SESSION_HPP
#define PLATFORM_SPORT_PAGE_SESSION_HPP
#include "platform/sport-page/files.hpp"
#include "platform/idrive/page_runtime.hpp"
#include <sys/stat.h>

#ifndef SPORT_PROOF_MS
#define SPORT_PROOF_MS 120000
#define SPORT_DRAW_PROOF_MS 20000
#endif

namespace sport_page {
// the library file this page was loaded from
struct Install {
    dev_t device;
    ino_t file;
    time_t written;
    off_t size;
    bool known;
};
inline Install installed() {
    struct stat s;
    Install now = Install();
    if (stat(files.library, &s) == 0) {
        now.device = s.st_dev;
        now.file = s.st_ino;
        now.written = s.st_mtime;
        now.size = s.st_size;
        now.known = true;
    }
    return now;
}
// A page that keeps running after a reinstall must leave the new library's proofs alone.
// A lookup that failed says nothing either way.
enum Owner { ours, replaced, unknown };
inline Owner owner(const Install& origin) {
    const Install now = installed();
    if (!origin.known || !now.known) return unknown;
    const bool equal = origin.device == now.device && origin.file == now.file &&
                       origin.written == now.written && origin.size == now.size;
    return equal ? ours : replaced;
}

inline void note(const char* message) {
    page_runtime::log(files.page_log, message);
    printf("%s %s\n", files.tag, message);
    fflush(stdout);
}
// only a marker that can be read counts
inline bool present(const char* path) {
    return access(path, F_OK) == 0;
}
// An installation proves its start once. Later starts leave no attempt that a short drive could strand.
inline bool allow() {
    const page_guard::Paths& guard = files.guard;
    const char* reason = 0;
    const bool ok = present(files.proven) ? page_guard::allow_proven(guard, reason) : page_guard::allow(guard, reason);
    note(reason);
    if (!ok || present(files.displayed) || !present(files.active)) return ok;
    // the head unit went down while the panel was drawn for the first time
    if (!page_guard::mark(guard.directory, guard.disabled, guard.disabled_tmp)) note("disable write failed");
    note("skip: first display interrupted; disabled");
    return false;
}
// Either proof is written before its attempt goes, so a power cut between the two leaves the proof.
// The attempt goes even when the proof could not be written; false asks for another try.
inline bool proveStart(const Install& origin) {
    const Owner who = owner(origin);
    const bool kept = who == replaced ||
                      (who == ours && page_guard::mark(files.guard.directory, files.proven, files.proven_tmp));
    const bool cleared = page_guard::prove(files.guard) || page_guard::absent(files.guard.attempt);
    return kept && cleared;
}
inline bool beginDrawing() {
    return page_guard::mark(files.guard.directory, files.active, files.active_tmp);
}
// The attempt is this page's own and goes unless the library was certainly replaced. The proof needs certainty.
inline bool endDrawing(const Install& origin, bool proven) {
    const Owner who = owner(origin);
    if (who == replaced) return false;
    const char* folder = files.guard.directory;
    const bool kept = proven && who == ours && page_guard::mark(folder, files.displayed, files.displayed_tmp);
    unlink(files.active);
    page_guard::sync_directory(folder);
    return kept;
}
inline void clearRequests() {
    unlink(files.want);
}
}
#endif
