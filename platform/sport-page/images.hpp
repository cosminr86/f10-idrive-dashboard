// SPDX-License-Identifier: GPL-3.0-only
// a range of Classic image models and helpers that select glyphs and levels in it
#ifndef PLATFORM_SPORT_PAGE_IMAGES_HPP
#define PLATFORM_SPORT_PAGE_IMAGES_HPP

namespace sport_page {
template<unsigned first, unsigned last> struct ImageSet {
    enum { start = first };
    unsigned ids[last - first + 1];

    unsigned& at(unsigned model) { return ids[model - first]; }

    void number(unsigned model, unsigned base, unsigned cells, int value, bool valid, unsigned caption = 0) {
        const bool sign = valid && value < 0;
        unsigned digits = !valid ? 0 : sign ? -value : value;
        unsigned count = 1 + sign;
        for (unsigned n = digits; n >= 10; n /= 10) ++count;
        if (count > cells) count = cells;
        if (caption) at(caption) = base + 11 + count;
        for (unsigned i = 0; i < cells; ++i) {
            unsigned glyph = 11;
            if (i < count) {
                glyph = !valid || (sign && i+1 == count) ? 10 : digits % 10;
                digits /= 10;
            }
            at(model + (caption && i < count ? count-1-i : i)) = base + glyph;
        }
    }

    static unsigned level(int value, unsigned limit, unsigned count) {
        if (value <= 0) return 0;
        if (unsigned(value) >= limit) return count;
        return (value * count + limit/2) / limit;
    }
};
}
#endif
