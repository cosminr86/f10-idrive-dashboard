#include <fcntl.h>
#include <sys/stat.h>
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#ifdef _WIN32
static inline int geteuid() { return 0; }
static inline int fsync(int) { return 0; }
#endif
