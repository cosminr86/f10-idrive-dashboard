// SPDX-License-Identifier: GPL-3.0-only
// the types of the page plan: what panel/layout.py (from the layout of the editor) tells the page code about each value
#ifndef APPS_CAR_F10_PAGE_PLAN_TYPES_HPP
#define APPS_CAR_F10_PAGE_PLAN_TYPES_HPP

namespace sport_page {
// what a value on the page can show
enum Shown {
    kCabin, kWater, kOil, kGearbox, kGear, kBattery, kExhaust, kKm, kPressure, kSoot,
    kTireP0, kTireP1, kTireP2, kTireP3,   // pressure of the wheels: front left, front right, rear left, rear right
    kTireT0, kTireT1, kTireT2, kTireT3,   // temperature of the same wheels
    kShownCount
};

enum { plan_max_rules = 4, plan_max_sets = 5 };

// a colour rule: from the value (as a whole number of its smallest unit) at most / at least limit the digits take colour set number "set"
struct PlanRule {
    bool at_most;
    int limit;
    unsigned char set;
};

// One value: cells digit cells (models first_cell, first_cell + 1, ...) from the sets of pictures (twelve each: 0 to 9, a
// minus, nothing; the first colour is the normal one); the cell number "point" (-1: none) shows its figure with a decimal
// point at its left, from the wider pictures in point_set; and a pill (model pill, 0 without).
struct PlanValue {
    unsigned char shown, cells, decimals;
    int point;
    unsigned pill, pill_image, first_cell;
    unsigned set[plan_max_sets], point_set[plan_max_sets];
    unsigned char rules;
    PlanRule rule[plan_max_rules];
};
}
#endif
