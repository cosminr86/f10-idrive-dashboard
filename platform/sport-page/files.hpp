// SPDX-License-Identifier: GPL-3.0-only
// the files of one app's Sport page, defined by that app
#ifndef PLATFORM_SPORT_PAGE_FILES_HPP
#define PLATFORM_SPORT_PAGE_FILES_HPP
#include "platform/idrive/startup_guard.hpp"

namespace sport_page {
struct Files {
    page_guard::Paths guard;
    const char *proven, *proven_tmp, *active, *active_tmp, *displayed, *displayed_tmp;
    const char *library, *reader, *reader_log, *want, *want_tmp, *did, *page_log, *tag;
};
extern const Files files;
}

// home is the install folder; the RAM files are full paths
#define SPORT_PAGE_FILES(home, library, want, did, loaded, page_log, reader_log, tag) {                        \
    {home, home "/armed", home "/attempt", home "/attempt.tmp", home "/disabled", home "/disabled.tmp", loaded,  \
     "/fs/usb0/disable_aacp.txt", "/fs/usb1/disable_aacp.txt"},                                                 \
    home "/proven", home "/proven.tmp", home "/active", home "/active.tmp", home "/displayed",                   \
    home "/displayed.tmp", home "/" library, home "/nbt_sport", reader_log, want, want ".tmp", did, page_log, tag \
}
#endif
