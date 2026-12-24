// SPDX-License-Identifier: GPL-3.0-only
// The reads of the car page. Three control units sit behind the same diagnostic tunnel; the address of the unit is
// a byte of the tunnel header.
//   DDE 0x12  the DPF values from the installed identifier table. The N47 DDE refuses a plain 0x22 on these
//             identifiers (NRC 0x31), so each read goes the way ISTA does it: clear dynamic identifier F303 (2C 03),
//             define it as the wanted field of the source identifier (2C 01), read it (22 F303).
//   RDC 0x20  the four wheel electronics, one block per wheel: 22 DCD5 .. DCD8 (SGBD RDCUDS)
//   EGS 0x18  the gearbox: 22 DA12 oil temperature (raw - 48), 22 DA2E gear (SGBD GSB231)
// Other cars keep the same values elsewhere: extra-ids.cfg lists identifiers to try when these are not known.
// The RDC and EGS identifiers were read with EDIABAS on this car (Tool32 over ENET). Their units are optional: a
// refusal or a value that makes no sense only puts that one metric aside for a while, it never ends the reader.
#ifndef APPS_CAR_F10_READER_METRICS_HPP
#define APPS_CAR_F10_READER_METRICS_HPP

#include "apps/car-f10/reader/wire.hpp"
#include "apps/car-f10/dids.hpp"
#include <stddef.h>
#include <string.h>
#include <vector>

namespace sport {

enum Result { kBad, kPending, kRefused, kRange, kValue, kAck, kSkip };
enum { kCoreDdeMetrics = 4, kDynamic = 0xF303, kDde = 0x12, kRdc = 0x20, kEgs = 0x18 };

inline const dpf_dids::Table& table() {
    static dpf_dids::Table loaded;
    static bool tried = false;
    if (!tried) {
        tried = true;
        loaded.load(DPF_F10_DIDS_PATH);
    }
    return loaded;
}

inline bool isDde(Metric metric) { return ddeSlot(metric) >= 0; }

// the four core DPF values are required when asked for; tyres, gearbox and extra engine values are optional and never end the reader
inline bool optional(Metric metric) { return unsigned(metric) >= kCoreDdeMetrics && unsigned(metric) < unsigned(kCount); }

// where a value is asked for: the built-in identifier, or one of apps/car-f10/extra-ids.cfg compiled in by the build.
// The engine values are not here, their identifiers are in the installed table
struct Source { unsigned metric, address, did; };

inline const Source* extraSources() {
    static const Source list[] = {
#ifdef CAR_EXTRA_IDS
#include CAR_EXTRA_IDS
#endif
        {kCount, 0, 0}};
    return list;
}

// which source of a value is in use: 0 is the built-in one, n is the n-th extra one listed for it
inline unsigned& choice(Metric metric) {
    static unsigned chosen[kCount] = {};
    return chosen[metric];
}

inline Source source(Metric metric) {
    unsigned n = choice(metric);
    for (const Source* extra = extraSources(); n && extra->metric != kCount; ++extra)
        if (extra->metric == unsigned(metric) && !--n) return *extra;
    const Source builtIn = {unsigned(metric), metric <= kTyre3 ? unsigned(kRdc) : unsigned(kEgs),
                            metric <= kTyre3 ? 0xDCD5u + unsigned(metric - kTyre0) : metric == kGearboxOil ? 0xDA12u : 0xDA2Eu};
    return builtIn;
}

// the unit does not know the identifier in use: take the next one, after the last the built-in one again
inline void nextSource(Metric metric) {
    unsigned count = 0;
    for (const Source* extra = extraSources(); extra->metric != kCount; ++extra)
        if (extra->metric == unsigned(metric)) ++count;
    choice(metric) = (choice(metric) + 1) % (count + 1);
}

inline unsigned unit(Metric metric) { return isDde(metric) ? unsigned(kDde) : source(metric).address; }

inline unsigned steps(Metric metric) { return isDde(metric) ? 3u : 1u; }

// how often a metric is read. The tunnel carries about three exchanges a second whatever is asked, and one value of the
// engine unit costs three of them, so each is read only as often as it changes: the gear within a second (it goes first,
// see Session::queue), the gearbox oil and the DPF pressure every 3 s, the exhaust every 5 s, the soot, which builds up
// over many minutes, every 30 s, the km since the regeneration every minute and the tyres every 5 minutes (one read gives
// the pressure and the temperature of a wheel together). The page keeps the last value in between. The page asks only for
// what its layout shows; with several fast engine values the times stretch: in a simulation with gear, boost, engine speed
// and torque together the gear came every 1.3 s and the other three about every 3 s
inline long long period(Metric metric) {
    switch (metric) {
        case kGear: return 1000;
        case kRpm: case kMap: case kTorque: case kPedal: case kSpeed: return 1500;
        case kGearboxOil: case kPressure: case kRail: case kOilPressure: case kAirFlow: return 3000;
        case kExhaust: case kChargeTemp: case kIntakeTemp: return 5000;
        case kSoot: case kAmbient: case kFuelTemp: return 30000;
        case kKm: case kAsh: return 60000;
        case kTyre0: case kTyre1: case kTyre2: case kTyre3: return 300000;
        default: return 3000;
    }
}

inline unsigned did(Metric metric) {
    if (unsigned(metric) >= unsigned(kCount)) return 0;
    const int slot = ddeSlot(metric);
    return slot >= 0 ? unsigned(table().rows[slot].did) : source(metric).did;
}

// the number of bytes of the field a value is made of (for the log)
inline unsigned fieldBytes(Metric metric) {
    const int slot = ddeSlot(metric);
    return slot >= 0 ? table().rows[slot].bytes : metric <= kTyre3 ? 12u : 2u;
}

// the tunnel header with the unit's address, then the length and the UDS request
inline std::vector<uint8_t> frame(unsigned address, const uint8_t* uds, unsigned count) {
    uint8_t head[9] = {0x63, 0xF0, 0x31, 0x01, 0x0F, 0x0B, uint8_t(address), 0, uint8_t(count)};
    std::vector<uint8_t> bytes(head, head + sizeof head);
    bytes.insert(bytes.end(), uds, uds + count);
    return bytes;
}

// DDE: step 0 clears the dynamic identifier, step 1 defines it, step 2 reads it. Others: step 0 reads
inline std::vector<uint8_t> request(Metric metric, unsigned step) {
    const unsigned id = did(metric);
    if (!id || step >= steps(metric)) return std::vector<uint8_t>();
    const int slot = ddeSlot(metric);
    if (slot < 0) {
        const uint8_t read[] = {0x22, uint8_t(id >> 8), uint8_t(id)};
        return frame(unit(metric), read, sizeof read);
    }
    const dpf_dids::Row& row = table().rows[slot];
    if (step == 0) {
        const uint8_t clear[] = {0x2C, 0x03, 0xF3, 0x03};
        return frame(kDde, clear, sizeof clear);
    }
    if (step == 1) {
        const uint8_t define[] = {0x2C, 0x01, 0xF3, 0x03, uint8_t(id >> 8), uint8_t(id),
                                  uint8_t(row.first + 1), uint8_t(row.bytes)};
        return frame(kDde, define, sizeof define);
    }
    const uint8_t read[] = {0x22, 0xF3, 0x03};
    return frame(kDde, read, sizeof read);
}

inline unsigned be16(const uint8_t* p) { return (unsigned(p[0]) << 8) | p[1]; }

struct Reading {
    int value;
    unsigned raw, nrc, bytes;
    Reading() : value(0), raw(0), nrc(0), bytes(0) {}
};

inline Result negativeReply(unsigned code, Reading& out) {
    out.nrc = code;
    return code == 0x78 ? kPending : kRefused;
}

// a refusal of an optional unit only puts that metric aside, 0x78 still means wait
inline Result optionalRefusal(unsigned code, Reading& out) {
    out.nrc = code;
    return code == 0x78 ? kPending : kSkip;
}

// bytes after 62 DC Dx: identifier of the wheel electronics (4), position (1), pressure in mbar (2),
// temperature in degrees C (1), target pressure (2), good receptions (2), ...
inline bool tyreField(const uint8_t* d, size_t size, Reading& out) {
    if (size < 12) return false;
    const unsigned position = d[4], millibar = be16(d + 5);
    const int celsius = int8_t(d[7]);
    if (position > 3 || !millibar || millibar > 9999 || celsius < -40 || celsius > 120) return false;
    out.raw = millibar;
    out.value = packTyre(position, celsius, millibar);
    return true;
}

inline bool gearboxField(Metric metric, const uint8_t* d, size_t size, Reading& out) {
    if (size < 2) return false;
    out.raw = be16(d);
    if (metric == kGearboxOil) {
        const int celsius = int(out.raw) - 48;
        if (celsius < -40 || celsius > 215) return false;
        out.value = celsius;
        return true;
    }
    if (out.raw > 255) return false;
    out.value = int(out.raw);
    return true;
}

inline Result decode(Metric metric, unsigned step, const uint8_t* p, size_t size, Reading& out) {
    out = Reading();
    if (!did(metric) || step >= steps(metric) || !p || size < 5 || be16(p) != 0xF063) return kBad;
    const bool soft = optional(metric);
    // the head unit itself refuses (F0 63 7F 31 nrc)
    if (size == 5 && p[2] == 0x7F && p[3] == 0x31) return soft ? optionalRefusal(p[4], out) : negativeReply(p[4], out);
    if (size < 12 || p[2] != 0x71 || p[3] != 1 || be16(p + 4) != 0x0F0B || p[6] != unit(metric)) return kBad;
    const unsigned count = be16(p + 7);
    if (size - 9 != count) return kBad;
    const uint8_t* uds = p + 9;
    const int slot = ddeSlot(metric);
    if (slot < 0) {
        if (count == 3 && uds[0] == 0x7F && uds[1] == 0x22) return optionalRefusal(uds[2], out);
        if (count < 3 || uds[0] != 0x62 || be16(uds + 1) != did(metric)) return kBad;
        out.bytes = count - 3;
        const bool ok = metric <= kTyre3 ? tyreField(uds + 3, count - 3, out) : gearboxField(metric, uds + 3, count - 3, out);
        return ok ? kValue : kSkip;
    }
    if (count == 3 && uds[0] == 0x7F && uds[1] == (step == 2 ? 0x22 : 0x2C))
        return soft ? optionalRefusal(uds[2], out) : negativeReply(uds[2], out);
    if (step < 2) return count >= 4 && uds[0] == 0x6C && uds[1] == (step == 0 ? 3 : 1) &&
                         be16(uds + 2) == kDynamic ? kAck : kBad;
    if (count != 3 + table().rows[slot].bytes || uds[0] != 0x62 || be16(uds + 1) != kDynamic) return kBad;
    out.bytes = table().rows[slot].bytes;
    return table().decodeField(slot, uds + 3, count - 3, out.raw, out.value) ? kValue : (soft ? kSkip : kRange);
}

}

#endif
