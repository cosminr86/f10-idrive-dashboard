// minimal QNX declarations, only to check that the code compiles on a PC
#pragma once
#include <signal.h>
#include <sys/types.h>
struct inheritance { unsigned long flags; pid_t pgroup; sigset_t sigmask, sigdefault; };
#define SPAWN_SETGROUP 1
#define SPAWN_SETSIGDEF 2
#define SPAWN_SETSIGMASK 4
#define SPAWN_NOZOMBIE 8
#define SPAWN_NEWPGROUP 0
#define SPAWN_FDCLOSED -1
extern "C" pid_t spawn(const char*, int, const int*, const struct inheritance*, char* const*, char* const*);
