// SPDX-License-Identifier: GPL-3.0-only
// the plan the host test of the page uses: the same kinds of values as a layout from the editor, at fixed models
#ifndef TESTS_TEST_PLAN_HPP
#define TESTS_TEST_PLAN_HPP
#include "apps/car-f10/page/plan_types.hpp"

namespace sport_page {
struct GeneratedPlan {
    enum { first = 200, models = 60 };
    enum { ring = 200, arms = 201, lights_front = 205, lights_rear = 206, dpf_pill = 207, dpf_dot = 208, soot = 209, doors = 212 };
    enum { count = 17 };
    static const PlanValue* values() {
        static const PlanValue table[] = {
            {kCabin, 3, 1, 2, 216, 9000, 217, {1000, 0, 0, 0, 0}, {1100, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kWater, 3, 0, -1, 0, 0, 220, {1200, 1212, 1224, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {false, 105, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kOil, 3, 0, -1, 0, 0, 223, {1200, 1212, 1224, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {false, 130, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kGearbox, 3, 0, -1, 0, 0, 226, {1200, 1212, 1224, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 49, 1}, {false, 115, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kBattery, 3, 0, -1, 229, 9001, 230, {1200, 1224, 1236, 0, 0}, {0, 0, 0, 0, 0}, 2, {{true, 59, 1}, {true, 74, 2}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP0, 2, 1, 1, 0, 0, 233, {1300, 1312, 0, 0, 0}, {1400, 1412, 0, 0, 0}, 1, {{true, 19, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP1, 2, 1, 1, 0, 0, 235, {1300, 1312, 0, 0, 0}, {1400, 1412, 0, 0, 0}, 1, {{true, 19, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP2, 2, 1, 1, 0, 0, 237, {1300, 1312, 0, 0, 0}, {1400, 1412, 0, 0, 0}, 1, {{true, 19, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireP3, 2, 1, 1, 0, 0, 239, {1300, 1312, 0, 0, 0}, {1400, 1412, 0, 0, 0}, 1, {{true, 19, 1}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT0, 2, 0, -1, 0, 0, 241, {1500, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT1, 2, 0, -1, 0, 0, 243, {1500, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT2, 2, 0, -1, 0, 0, 245, {1500, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kTireT3, 2, 0, -1, 0, 0, 247, {1500, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kGear, 1, 0, -1, 249, 9002, 250, {1600, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kExhaust, 3, 0, -1, 0, 0, 251, {1200, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kKm, 3, 0, -1, 0, 0, 254, {1200, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
            {kPressure, 3, 0, -1, 0, 0, 257, {1200, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {{false, 0, 0}, {false, 0, 0}, {false, 0, 0}, {false, 0, 0}}},
        };
        return table;
    }
};
}
#endif
