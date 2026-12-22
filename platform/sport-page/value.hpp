// SPDX-License-Identifier: GPL-3.0-only
// signed thousandths from a scalar CDS property or one of its members
#ifndef PLATFORM_SPORT_PAGE_VALUE_HPP
#define PLATFORM_SPORT_PAGE_VALUE_HPP
#include "platform/sport-page/cds.hpp"

namespace sport_page {
namespace cds {
namespace detail {
inline bool digit(char c) { return c >= '0' && c <= '9'; }

inline bool decimal(const char*& p, int64_t* out) {
    token(p, "");
    const bool negative = *p == '-';
    if (negative || *p == '+') ++p;
    if (!digit(*p) || (*p == '0' && digit(p[1]))) return false;
    const uint64_t boundary = uint64_t(1) << 63;
    uint64_t whole = 0;
    do {
        if (out && whole > boundary / 10000) return false;
        whole = whole * 10 + unsigned(*p++ - '0');
    } while (digit(*p));
    unsigned fraction = 0, places = 0;
    if (*p == '.') {
        if (!digit(*++p)) return false;
        do {
            if (++places > 6) return false;
            if (places <= 3) fraction = fraction * 10 + unsigned(*p - '0');
            if (places == 4 && *p >= '5') ++fraction;
            ++p;
        } while (digit(*p));
    }
    if (!out) return true;
    while (places++ < 3) fraction *= 10;
    if (whole > boundary / 1000) return false;
    const uint64_t magnitude = whole * 1000 + fraction;
    if (magnitude > boundary - !negative) return false;
    *out = negative && magnitude ? -int64_t(magnitude - 1) - 1 : int64_t(magnitude);
    return true;
}

inline bool quoted(const char*& p, const char* name, bool& match) {
    if (!token(p, "\"")) return false;
    const char* start = p;
    while (*p != '"') {
        if (unsigned(*p) < 32 || unsigned(*p) > 126) return false;
        if (*p++ != '\\') continue;
        if (*p == 'u') {
            ++p;
            for (unsigned i = 0; i < 4; ++i) {
                if (!*p || !strchr("0123456789abcdefABCDEF", *p)) return false;
                ++p;
            }
        } else {
            if (!*p || !strchr("\"\\/bfnrt", *p)) return false;
            ++p;
        }
    }
    match = name && size_t(p - start) == strlen(name) && !memcmp(start, name, p - start);
    ++p;
    return true;
}

inline bool skip(const char*& p, unsigned depth) {
    if (token(p, "null") || token(p, "true") || token(p, "false")) return true;
    bool ignored;
    if (*p == '"') return quoted(p, 0, ignored);
    const bool object = token(p, "{");
    if (!object && !token(p, "[")) return decimal(p, 0);
    if (!depth) return false;
    const char* end = object ? "}" : "]";
    if (token(p, end)) return true;
    do {
        if (object && (!quoted(p, 0, ignored) || !token(p, ":"))) return false;
        if (!skip(p, depth - 1)) return false;
    } while (token(p, ","));
    return token(p, end);
}

inline bool member(const char*& p, const char* name, const char* inner, int64_t& value) {
    if (!token(p, "{")) return false;
    bool found = false;
    do {
        bool match;
        if (!quoted(p, name, match) || !token(p, ":")) return false;
        if (match) {
            if (found) return false;
            found = inner ? member(p, inner, 0, value) : decimal(p, &value);
            if (!found) return false;
        } else if (!skip(p, 8)) return false;
    } while (token(p, ","));
    return found && token(p, "}");
}
}

inline bool thousandths(const char* text, const char* outer, const char* inner, int64_t& out) {
    int64_t value = 0;
    if (!text || !outer || !*outer || (inner && !*inner)) return false;
    if (!detail::member(text, outer, inner, value) || !token(text, "") || *text) return false;
    out = value;
    return true;
}
}
}
#endif
