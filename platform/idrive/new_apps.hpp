// SPDX-License-Identifier: GPL-3.0-only
// what the new apps of one iDrive process share: who shows the notice, and when the last of them started
#ifndef PLATFORM_IDRIVE_NEW_APPS_HPP
#define PLATFORM_IDRIVE_NEW_APPS_HPP
#include "platform/idrive/ram_files.h"
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

namespace page_runtime {
inline int new_apps(int flags) {
    char path[64];
    snprintf(path, sizeof path, RAM3_APPS_NOTICE "-%u", unsigned(getpid()));
    return open(path, flags, 0644);
}

// true for the first app only
inline bool first_new_app(uint64_t started) {
    int fd = new_apps(O_WRONLY | O_CREAT | O_EXCL);
    const bool first = fd >= 0;
    if (!first) fd = new_apps(O_WRONLY);
    if (fd < 0) return false;
    const bool written = write(fd, &started, sizeof started) == ssize_t(sizeof started);
    close(fd);
    return first && written;
}

inline uint64_t last_new_app(uint64_t own) {
    uint64_t last = own;
    const int fd = new_apps(O_RDONLY);
    if (fd < 0) return own;
    const bool known = read(fd, &last, sizeof last) == ssize_t(sizeof last);
    close(fd);
    return known && last > own ? last : own;
}
}
#endif
