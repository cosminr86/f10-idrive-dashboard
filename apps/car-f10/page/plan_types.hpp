// SPDX-License-Identifier: GPL-3.0-only
// the types of the page plan: what panel/layout.py (from the layout of the editor) tells the page code about each value.
// The plan is a file of the app (plan.cfg), so a new layout needs no new build of the library
#ifndef APPS_CAR_F10_PAGE_PLAN_TYPES_HPP
#define APPS_CAR_F10_PAGE_PLAN_TYPES_HPP

namespace sport_page {
// what a value on the page can show (indices 0..17 stay fixed for existing plan.cfg files)
enum Shown {
    kCabin, kWater, kOil, kGearbox, kGear, kBattery, kExhaust, kKm, kPressure, kSoot,
    kTireP0, kTireP1, kTireP2, kTireP3,   // pressure of the wheels: front left, front right, rear left, rear right (bar)
    kTireT0, kTireT1, kTireT2, kTireT3,   // temperature of the same wheels
    kAsh, kRpm, kBoost, kIntakeTemp, kChargeTemp, kRail, kSpeed, kTorque,
    kTurboCooldown, kAirFlow, kPedal, kOilPressure, kFuelTemp,
    kTireP0Psi, kTireP1Psi, kTireP2Psi, kTireP3Psi,
    kKmMi, kSpeedMph, kBoostPsi, kOilPressurePsi,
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

// the models of the page start at plan_first; a page has at most 60 of them (panel/layout.py keeps two of iDrive's 60
// images for the backdrops)
enum { plan_first = 200, plan_max_models = 60, plan_max_values = 60 };

// the whole page: how many models it uses, where the fixed things are (0: not on the page) and the values
struct PlanData {
    unsigned models, ring, arms, lights_front, lights_rear, dpf_pill, dpf_dot, soot, doors, count;
    PlanValue values[plan_max_values];
};
}
#endif
