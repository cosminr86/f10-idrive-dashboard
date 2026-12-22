// SPDX-License-Identifier: GPL-3.0-only
// the four CDS messages used by the Sport page on Classic iDrive
#ifndef PLATFORM_SPORT_PAGE_CDS_HPP
#define PLATFORM_SPORT_PAGE_CDS_HPP

#include "platform/sport-page/samples.hpp"

namespace sport_page {
namespace cds {
inline bool token(const char*& p, const char* text) {
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') ++p;
    const size_t count = strlen(text);
    if (strncmp(p, text, count)) return false;
    p += count;
    return true;
}

inline bool number(const char*& p, Field field, Sample& out, uint64_t stamp) {
    if (!token(p, ":")) return false;
    if (token(p, "null")) return true;
    const bool negative = *p == '-';
    if (negative) ++p;
    if (*p < '0' || *p > '9' || (*p == '0' && p[1] >= '0' && p[1] <= '9')) return false;
    int n = 0;
    do {
        n = n * 10 + *p++ - '0';
        if (n > 99999) return false;
    } while (*p >= '0' && *p <= '9');
    const int value = negative ? -n : n;
    if (allowed(field, value)) {
        out.stamp = stamp;
        out.value = value;
    }
    return true;
}

inline bool temperatures(const char*& p, Sample* dest, uint64_t stamp) {
    if (!token(p, "\"temperature\"") || !token(p, ":") || !token(p, "{")) return false;
    bool seenCoolant = false, seenOil = false;
    do {
        if (!seenCoolant && token(p, "\"engine\"")) {
            seenCoolant = true;
            if (!number(p, coolant, dest[coolant], stamp)) return false;
        } else if (!seenOil && token(p, "\"oil\"")) {
            seenOil = true;
            if (!number(p, oil, dest[oil], stamp)) return false;
        } else return false;
    } while (token(p, ","));
    return token(p, "}");
}

inline bool parse(Field route, const char* text, Sample* dest, uint64_t stamp) {
    static const char* const names[] = {"\"RPMSpeed\"", "\"speedActual\"", "\"torque\""};
    if (!text || !stamp || !token(text, "{")) return false;
    if (route == coolant) {
        if (!temperatures(text, dest, stamp)) return false;
    } else {
        if (route < rpm || route > torque || !token(text, names[route])) return false;
        if (!number(text, route, dest[route], stamp)) return false;
    }
    return token(text, "}") && token(text, "") && !*text;
}

// a rejected message invalidates only the fields belonging to its subscription
inline bool accept(Field route, const char* text, Sample* samples, uint64_t stamp) {
    if (route < rpm || route > coolant) return false;
    Sample decoded[5] = {};
    const bool ok = parse(route, text, decoded, stamp);
    samples[route] = ok ? decoded[route] : Sample();
    if (route == coolant) samples[oil] = ok ? decoded[oil] : Sample();
    return ok;
}
}
}
#endif
