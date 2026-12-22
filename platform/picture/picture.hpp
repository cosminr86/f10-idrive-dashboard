// SPDX-License-Identifier: GPL-3.0-only
// atomically exchange complete image records
#ifndef PLATFORM_PICTURE_FRAME_HPP
#define PLATFORM_PICTURE_FRAME_HPP
#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

enum { max_bytes = 131072, panel_width = 1024, panel_height = 374 };

struct Response {
    uint64_t stamp;
    unsigned owner, generation, sequence, bytes, checksum;
};

static inline unsigned digest(const unsigned char* data, unsigned size) {
    unsigned code = 2166136261u;
    for (unsigned i = 0; i < size; ++i) code = (code ^ data[i]) * 16777619u;
    return code;
}

static inline bool recent(uint64_t now, uint64_t stamp, unsigned age_ms) {
    return stamp && stamp <= now && now - stamp < age_ms;
}

static inline bool publish(const char* path, const char* tmp, const void* first, unsigned a,
                           const void* second = 0, unsigned b = 0) {
    unlink(tmp);
    const int fd = open(tmp, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0) return false;
    bool ok = write(fd, first, a) == (ssize_t)a && (!b || write(fd, second, b) == (ssize_t)b);
    if (close(fd) != 0) ok = false;
    if (ok && rename(tmp, path) == 0) return true;
    unlink(tmp);
    return false;
}

static inline int open_record(const char* path) {
    const int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    struct stat s;
    if (fstat(fd, &s) == 0 && S_ISREG(s.st_mode) && s.st_uid == geteuid()) return fd;
    close(fd);
    return -1;
}
#endif
