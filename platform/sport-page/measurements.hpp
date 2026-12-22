// SPDX-License-Identifier: GPL-3.0-only
// the DME fills gaps in the live HMI stream and never overrides a fresh CDS value
#ifndef PLATFORM_SPORT_PAGE_MEASUREMENTS_HPP
#define PLATFORM_SPORT_PAGE_MEASUREMENTS_HPP

#include "platform/sport-page/samples.hpp"

namespace sport_page {
// DME fallback: MEVD17.2 DIDs, known for the N55 only, so off by default and the pages show CDS values only.
// Build with SPORT_DME_FALLBACK=1 only for an N55 with MEVD17.2.
#ifndef SPORT_DME_FALLBACK
#define SPORT_DME_FALLBACK 0
#endif
const bool dme_fallback = SPORT_DME_FALLBACK;

inline unsigned missing(const Sample* cds, uint64_t now) {
    const unsigned valid = display(cds, now).valid;
    unsigned mask = 0;
    if (!(valid & SPORT_RPM)) mask |= 1;
    if (!(valid & SPORT_KMH)) mask |= 2;
    if (!(valid & SPORT_COOLANT)) mask |= 4;
    if (!(valid & SPORT_OIL)) mask |= 8;
    return mask;
}

inline unsigned demandMask(const Sample* cds, uint64_t now, uint64_t firstQuery, bool fallback = dme_fallback) {
    if (!fallback || !firstQuery || firstQuery > now || now - firstQuery < 2200) return 0;
    return missing(cds, now);
}

inline SportData liveValues(const Sample* cds, const Sample* did, uint64_t now) {
    Sample merged[5];
    const unsigned valid = display(cds, now).valid;
    for (unsigned i = 0; i < 5; ++i) {
        merged[i] = cds[i];
        if (i != torque && !(valid & (1u << i)) && recent(now, did[i].stamp, 2200)) merged[i] = did[i];
    }
    return display(merged, now);
}
}
#endif
