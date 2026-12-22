// SPDX-License-Identifier: GPL-3.0-only
// made by panel/layout.py from panel/layout.json (build.py writes it): do not edit
#ifndef APPS_CAR_F10_PAGE_PLAN_HPP
#define APPS_CAR_F10_PAGE_PLAN_HPP
#include "apps/car-f10/page/plan_types.hpp"

namespace sport_page {
struct GeneratedPlan {
    enum { first = 200, models = 57 };
    enum { ring = 0 };   // 0: not on the page
    enum { arms = 0 };   // 0: not on the page
    enum { lights_front = 200 };   // 0: not on the page
    enum { lights_rear = 201 };   // 0: not on the page
    enum { dpf_pill = 202 };   // 0: not on the page
    enum { dpf_dot = 203 };   // 0: not on the page
    enum { soot = 204 };   // 0: not on the page
    enum { doors = 207 };   // 0: not on the page
    enum { count = 17 };
    static const PlanValue* values() {
        static const PlanValue table[] = {
            {kCabin, 3, 1, 2, 211, 58024, 212, {58000, 0, 0, 0, 0}, {58012, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kWater, 3, 0, -1, 0, 0, 215, {58025, 58037, 58049, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {false, 105, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kOil, 3, 0, -1, 0, 0, 218, {58025, 58037, 58049, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {false, 130, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kGearbox, 3, 0, -1, 0, 0, 221, {58025, 58037, 58049, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 49, 1}, {false, 115, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kBattery, 3, 0, -1, 224, 58073, 225, {58025, 58049, 58061, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {true, 74, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP2, 2, 1, 1, 0, 0, 228, {58074, 58086, 0, 0, 0}, {58098, 58110, 0, 0, 0}, 1, {{true, 20, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP0, 2, 1, 1, 0, 0, 230, {58074, 58086, 0, 0, 0}, {58098, 58110, 0, 0, 0}, 1, {{true, 20, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP3, 2, 1, 1, 0, 0, 232, {58074, 58086, 0, 0, 0}, {58098, 58110, 0, 0, 0}, 1, {{true, 20, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP1, 2, 1, 1, 0, 0, 234, {58074, 58086, 0, 0, 0}, {58098, 58110, 0, 0, 0}, 1, {{true, 20, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT0, 2, 0, -1, 0, 0, 236, {58122, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT2, 2, 0, -1, 0, 0, 238, {58122, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT1, 2, 0, -1, 0, 0, 240, {58122, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT3, 2, 0, -1, 0, 0, 242, {58122, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kExhaust, 3, 0, -1, 0, 0, 244, {58025, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kGear, 1, 0, -1, 247, 58146, 248, {58134, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kKm, 4, 0, -1, 0, 0, 249, {58147, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kPressure, 4, 0, -1, 0, 0, 253, {58147, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
        };
        return table;
    }
};
}
#endif
