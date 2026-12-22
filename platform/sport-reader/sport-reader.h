// SPDX-License-Identifier: GPL-3.0-only
// display units and the record format shared by a Sport page and its DME reader
#ifndef PLATFORM_SPORT_READER_SPORT_READER_H
#define PLATFORM_SPORT_READER_SPORT_READER_H

#define SPORT_DID_VERSION "S2 "

typedef struct {
    int rpm, kmh, nm, coolant, oil;
    unsigned valid;
} SportData;

enum SportValid {
    SPORT_RPM = 1u, SPORT_KMH = 2u, SPORT_NM = 4u, SPORT_COOLANT = 8u,
    SPORT_OIL = 16u, SPORT_ALL = 31u
};

#ifdef __cplusplus
#include "platform/picture/picture.hpp"

namespace sport {
// the RAM files of one app's reader, defined by that app; every app names the same lock
struct Files {
    const char *lock, *want, *did, *did_new;
};
extern const Files files;
}
#endif
#endif
