// SPDX-License-Identifier: GPL-3.0-only
// per-field timestamps for the DME and the local CDS callbacks
#ifndef PLATFORM_SPORT_PAGE_SAMPLES_HPP
#define PLATFORM_SPORT_PAGE_SAMPLES_HPP

#include "platform/sport-page/files.hpp"
#include "platform/sport-reader/sport-reader.h"
#include <string.h>

namespace sport_page {
enum Field { rpm, speed, torque, coolant, oil };
struct Sample {
    uint64_t stamp;
    int value;
};

inline bool allowed(int i, int v) {
    switch (i) {
    case rpm: return v >= 0 && v <= 9000;
    case speed: return v >= 0 && v <= 400;
    case torque: return v >= -999 && v <= 2000;
    default: return v >= -40 && v <= 200;
    }
}

inline void mergeRecord(const char* record, Sample* dest, uint64_t now, uint64_t since) {
    if (!record) return;
    unsigned long long ms[4];
    int v[4];
    char extra;
    if (sscanf(record, SPORT_DID_VERSION "%19llu %6d %19llu %6d %19llu %6d %19llu %6d %c",
               ms, v, ms+1, v+1, ms+2, v+2, ms+3, v+3, &extra) != 8) return;
    const int fields[] = {rpm, speed, coolant, oil};
    for (int k = 0; k < 4; ++k) {
        const int i = fields[k];
        if (ms[k] >= since && recent(now, ms[k], 2200) && ms[k] >= dest[i].stamp && allowed(i, v[k])) {
            dest[i].stamp = ms[k];
            dest[i].value = v[k];
        }
    }
}

inline SportData display(const Sample* fields, uint64_t now) {
    SportData data = SportData();
    int* values[] = {&data.rpm, &data.kmh, &data.nm, &data.coolant, &data.oil};
    for (int i = 0; i < 5; ++i) {
        if (recent(now, fields[i].stamp, i >= coolant ? 5000 : 2200) && allowed(i, fields[i].value)) {
            data.valid |= 1u << i;
            *values[i] = fields[i].value;
        }
    }
    return data;
}

inline bool readRecord(char (&line)[128]) {
    const int fd = open_record(files.did);
    if (fd < 0) return false;
    const ssize_t count = read(fd, line, sizeof line);
    close(fd);
    if (count < 2 || count >= (ssize_t)sizeof line || line[count-1] != '\n' || memchr(line, 0, count)) return false;
    line[count] = 0;
    return true;
}

inline unsigned refusedField(const char* line, uint64_t now, uint64_t since) {
    unsigned long long started;
    unsigned mask;
    char extra;
    if (sscanf(line, SPORT_DID_VERSION "refused %19llu %2u %c", &started, &mask, &extra) != 2) return 0;
    if (!started || started < since || started > now || mask > 8 || (mask & (mask - 1))) return 0;
    return mask;
}
}
#endif
