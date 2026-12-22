// SPDX-License-Identifier: GPL-3.0-only
// identify the MOST diagnostic tunnel and check the response route
#ifndef PLATFORM_SPORT_READER_ROUTE_HPP
#define PLATFORM_SPORT_READER_ROUTE_HPP

#include "platform/most-dsi/most/msg.hpp"

namespace sport {

enum { kBlock = 6, kInst = 0xF0, kFunction = 0x050, kKey = (kBlock << 8) | kInst };

inline bool registryTarget(const uint8_t* p, size_t size, unsigned& target) {
    if (!p || size < 4 || (size - 4) % 4 || nbt::most::rdLe32(p) != (size - 4) / 4) return false;
    unsigned address = 0;
    for (size_t i = 4; i < size; i += 4) {
        if (nbt::most::rdLe16(p + i + 2) != kKey) continue;
        const unsigned candidate = nbt::most::rdLe16(p + i);
        if (!candidate) continue;
        if (candidate == 0xFFFF || (address && candidate != address)) return false;
        address = candidate;
    }
    if (target && address != target) return false;
    target = address;
    return true;
}

inline bool matches(const nbt::most::View& m, unsigned target, unsigned device) {
    return target && device && m.src == target && m.dst == device && m.op == 0xC &&
           m.fblock == kBlock && m.inst == kInst && m.fkt == kFunction;
}

}

#endif
