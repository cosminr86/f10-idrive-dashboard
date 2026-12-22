// SPDX-License-Identifier: GPL-3.0-only
// an app's programs run in independent process groups without inherited HMI graphics hooks
#ifndef PLATFORM_SPORT_PAGE_LAUNCH_HPP
#define PLATFORM_SPORT_PAGE_LAUNCH_HPP
#include "platform/sport-page/session.hpp"
#include <signal.h>
#include <spawn.h>
#include <string.h>

namespace sport_page {
inline pid_t launch(const char* program) {
    char path[128];
    if (snprintf(path, sizeof path, "%s", program) >= int(sizeof path)) return -1;
    char* args[] = {path, 0};
    char libs[] = "LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib:/boot/lib";
    char paths[] = "PATH=/bin:/usr/bin:/boot/bin";
    char* env[] = {libs, paths, 0};
    struct inheritance inh;
    memset(&inh, 0, sizeof inh);
    inh.flags = SPAWN_SETGROUP | SPAWN_SETSIGDEF | SPAWN_SETSIGMASK | SPAWN_NOZOMBIE;
    inh.pgroup = SPAWN_NEWPGROUP;
    sigfillset(&inh.sigdefault);
    sigemptyset(&inh.sigmask);
    const int fd = open(files.reader_log, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd < 0) return -1;
    if (lseek(fd, 0, SEEK_END) > 262144) ftruncate(fd, 0);
    const int fds[] = {SPAWN_FDCLOSED, fd, fd};
    const pid_t pid = spawn(path, 3, fds, &inh, args, env);
    close(fd);
    return pid;
}
inline bool alive(pid_t pid) {
    return pid > 1 && kill(pid, 0) == 0;
}
}
#endif
