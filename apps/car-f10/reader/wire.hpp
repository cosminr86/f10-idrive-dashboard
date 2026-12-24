// SPDX-License-Identifier: GPL-3.0-only
// What the car page and its reader agree on: the metrics and the record the reader leaves in RAM for the page.
#ifndef APPS_CAR_F10_READER_WIRE_HPP
#define APPS_CAR_F10_READER_WIRE_HPP

#include <stdint.h>
#include <stdio.h>

namespace sport {

// the order is the bit of the metric in the page's request and the place of its pair in the record
enum Metric {
    kSoot, kKm, kExhaust, kPressure,
    kTyre0, kTyre1, kTyre2, kTyre3,
    kGearboxOil, kGear,
    kAsh, kRpm, kMap, kAmbient, kIntakeTemp, kChargeTemp,
    kRail, kSpeed, kTorque, kAirFlow, kPedal, kOilPressure, kFuelTemp,
    kCount
};

// slot index in dpf_dids::Table (0..3 core DPF, 4..16 extra N47 DDE metrics), or -1 for non-DDE units
inline int ddeSlot(Metric metric) {
    if (unsigned(metric) < 4u) return int(metric);
    if (metric >= kAsh && metric < kCount) return 4 + int(metric - kAsh);
    return -1;
}

// The wheel is packed in one number: position (0 front left, 1 front right, 2 rear left, 3 rear right) in bits 24-25,
// the temperature plus 64 in bits 16-23, the pressure in millibar (absolute) in bits 0-15.
inline int packTyre(unsigned position, int celsius, unsigned millibar) {
    return int((position << 24) | (unsigned(celsius + 64) << 16) | millibar);
}
inline unsigned tyrePosition(int packed) { return (unsigned(packed) >> 24) & 3; }
inline int tyreCelsius(int packed) { return int((unsigned(packed) >> 16) & 0xFF) - 64; }
inline unsigned tyreMillibar(int packed) { return unsigned(packed) & 0xFFFF; }

// "C1 <time of the newest> " and then per metric the age of its value in ms (-1 when it has none) and the value
struct Record {
    long long newest, age[kCount];
    int value[kCount];
    Record() : newest(0), age(), value() {}
    bool has(unsigned metric) const { return metric < unsigned(kCount) && age[metric] >= 0; }
    long long time(unsigned metric) const { return newest - age[metric]; }
};

inline bool parseRecord(const char* line, Record& out) {
    out = Record();
    int used = 0;
    if (!line || sscanf(line, "C1 %lld%n", &out.newest, &used) != 1 || out.newest < 0) return false;
    for (int i = 0; i < kCount; ++i) {
        int step = 0;
        if (sscanf(line + used, " %lld %d%n", out.age + i, out.value + i, &step) != 2 || out.age[i] < -1) {
            out = Record();
            return false;
        }
        used += step;
    }
    if (line[used] != '\n' || line[used + 1]) { out = Record(); return false; }
    return true;
}

}

#endif
