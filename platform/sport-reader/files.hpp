// SPDX-License-Identifier: GPL-3.0-only
// monotonic timestamps, the reader lock and RAM records
#ifndef PLATFORM_SPORT_READER_FILES_HPP
#define PLATFORM_SPORT_READER_FILES_HPP

#include "platform/sport-reader/session.hpp"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace sport {

inline long long nowMs() {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time)) return -1;
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

inline bool lockReader() {
    const int fd = open(files.lock, O_WRONLY | O_CREAT, 0644);
    if (fd < 0) return false;
    struct flock lock;
    memset(&lock, 0, sizeof lock);
    lock.l_type = F_WRLCK;
    // closing any fd on the same inode releases the process lock
    if (fcntl(fd, F_SETLK, &lock) != -1) return true;
    close(fd);
    return false;
}

inline Demand demand() {
    const int fd = open(files.want, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return Demand(errno == ENOENT ? kIdle : kInvalid);
    char data[32];
    struct stat s;
    const bool owned = fstat(fd, &s) == 0 && S_ISREG(s.st_mode) && s.st_uid == geteuid();
    const ssize_t size = owned ? read(fd, data, sizeof data) : -1;
    if (close(fd) != 0 || size <= 0 || size != s.st_size) return Demand(kInvalid);
    return parseWant(data, size_t(size));
}

inline bool erase(const char* path) {
    return unlink(path) == 0 || errno == ENOENT;
}

inline bool clearSamples() {
    const bool removed = erase(files.did);
    return erase(files.did_new) && removed;
}

template<class Record> inline bool publish(const Record& record) {
    char line[128];
    const int n = record.format(line, sizeof line);
    if (n <= 0 || n >= (int)sizeof line) return false;
    const int fd = open(files.did_new, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    const bool written = write(fd, line, n) == n;
    return close(fd) == 0 && written && rename(files.did_new, files.did) == 0;
}

}

#endif
