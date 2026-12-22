// SPDX-License-Identifier: GPL-3.0-only
// the first start notice: one for all new apps, its countdown, its end and its OK button
#define NOTICE_CHECK_MS 2500
#define NOTICE_OPEN_MS 20
#define NOTICE_DONE_MS 900
#define RAM3_APPS_NOTICE "test-apps-notice"
#include "platform/idrive/test_notice_hmi.hpp"
#include <string.h>
#include <sys/wait.h>

using namespace bmw;

static PluginApp& app() {
    static IDispatcher dispatcher;
    static Bundle bundle;
    static PluginApp page(dispatcher, BasicString<char>("Test"), bundle, bundle);
    queued = 0;
    opened = closed = writes = 0;
    return page;
}

static void say(const char* message) { puts(message); }
static void forget() {
    char path[64];
    snprintf(path, sizeof path, RAM3_APPS_NOTICE "-%u", unsigned(getpid()));
    assert(!unlink(path));
}
static void show(bool shown) { assert(focus.function(focus.object, Parcel(shown))); }

static void countdown() {
    PluginApp& page = app();
    page_runtime::Notice notice(page, say);
    notice.start();
    runFor(100);
    assert(opened == 1 && !strcmp(texts[6], "Checking new apps for stability (0:03)..."));
    assert(!strcmp(texts[9], "Please wait") && !strcmp(texts[14], "OK"));
    show(true);
    runFor(1100);
    assert(!strcmp(texts[6], "Checking new apps for stability (0:02)..."));
    // another new app in the same iDrive leaves the notice to the first, which then waits for both
    const FocusHandler first = focus;
    page_runtime::Notice second(page, say);
    second.start();
    focus = first;
    runFor(2100);
    assert(opened == 1 && !closed && !strcmp(texts[6], "Checking new apps for stability (0:01)..."));
    runFor(1200);
    assert(opened == 1 && !closed && !strcmp(texts[6], "Successfully checked."));
    runFor(1800);
    assert(closed == 1);
    const unsigned written = writes;
    runFor(1200);
    assert(writes == written && opened == 1 && closed == 1);
    notice.close();
    forget();
}

static void dismissed() {
    page_runtime::Notice notice(app(), say);
    notice.start();
    runFor(100);
    show(true);
    assert(ok.function(ok.object, Parcel()) && closed == 1);
    const unsigned written = writes;
    runFor(3600);
    assert(opened == 1 && closed == 1 && writes == written);
    notice.close();
    forget();
}

// iDrive opens the popup only once the driver leaves its welcome screen
static void openedLate() {
    page_runtime::Notice notice(app(), say);
    notice.start();
    runFor(3200);
    assert(opened == 1 && !closed);
    show(true);
    runFor(100);
    assert(!strcmp(texts[6], "Successfully checked."));
    runFor(2200);
    assert(closed == 1);
    notice.close();
    forget();
}

// the record of an iDrive that ended does not silence the next one
static void earlierProcess() {
    const pid_t child = fork();
    if (!child) {
        page_runtime::Notice(app(), say).start();
        _exit(0);
    }
    assert(child > 0 && waitpid(child, 0, 0) == child);
    page_runtime::Notice notice(app(), say);
    notice.start();
    runFor(100);
    assert(opened == 1);
    notice.close();
    show(true);
    runFor(1200);
    assert(!closed);
    forget();
}

int main() {
    countdown();
    dismissed();
    openedLate();
    earlierProcess();
    puts("first start notice passed");
}
