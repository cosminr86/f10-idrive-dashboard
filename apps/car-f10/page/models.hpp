// SPDX-License-Identifier: GPL-3.0-only
// the car page: which installed image each model shows (one page: the car with tyres and interior, and the values at its side)
#ifndef APPS_CAR_F10_PAGE_MODELS_HPP
#define APPS_CAR_F10_PAGE_MODELS_HPP
#include "apps/car-f10/page/dpf_logic.hpp"
#include "apps/car-f10/page/plan_types.hpp"
#include "platform/sport-page/images.hpp"
#include "platform/sport-page/samples.hpp"
#include "platform/sport-page/screen.hpp"
#include <stdlib.h>
#include <string.h>

namespace sport_page {
// a reading in tenths or whole units, valid while its stamp is set
struct Reading {
    uint64_t stamp;
    int value;
    Reading() : stamp(0), value(0) {}
    void set(int v, uint64_t ms) { value = v; stamp = ms; }
    bool ok() const { return stamp != 0; }
};

struct Inputs {
    int peak_mg[4];                       // accelerating, braking, right, left: the largest since the page loaded
    Inputs() { for (unsigned i = 0; i < 4; ++i) peak_mg[i] = 0; }
    Reading lateral_mg, longitudinal_mg;  // right and acceleration are positive
    Reading interior10, battery, lights;
    Reading water, oil, gearbox;          // degrees C
    Reading gear;                         // 0..99, or 100..103 for P, R, N, D
    Reading tire10[4];                    // front left, front right, rear left, rear right, in tenths of bar
    Reading tire_mbar[4];                 // gauge pressure of the same wheels in millibar (for psi conversion)
    Reading tire_temp[4];                 // the same wheels, degrees C
    Reading soot, exhaust, pressure;      // DPF: g, degrees C (before the filter), hPa (difference)
    Reading km;                           // km since the last regeneration of the DPF
    Reading ash10, rpm, map_mbar, amb_mbar, intake_temp, charge_temp, rail, speed_kmh, torque_nm;
    Reading turbo_cooldown, air_flow, pedal, oil_mbar, fuel_temp;
    Reading door[4];                      // driver, passenger, rear driver's side, rear passenger's side: not 0 = open
};

// The page: the models of the plan (see plan_types.hpp and panel/layout.py: the values the user placed with the editor,
// the lights, the open doors, the filter and, if it was kept, the G circle) and the installed image each one shows.
struct Board : ImageSet<plan_first, plan_first + plan_max_models - 1> {
    explicit Board(const PlanData& p) : plan(p) { memset(this->ids, 0, sizeof this->ids); }
    const PlanData& plan;

    enum Static { backdrop = 260, backdrop_split = 261 };
    // installed image ids (the pictures of the values are numbered by the plan)
    enum Image {
        car = 56000, car_split = 56001, ring_image = 56002, ring_blank = 56003,
        dpf_pill_image = 56013, dpf_blank = 56014,
        dot_blank = 56015, dot_gray = 56016, dot_green = 56017, dot_red = 56018,
        front_on = 56034, front_off = 56035, rear_on = 56037, rear_off = 56038,
        // the figures of the soot on the filter picture
        soot_digits = 56210,
        // per arm 120 images: the lit length and, beyond it, a marker at the peak (peak * (peak + 1) / 2 + level)
        arms = 57000, arm_set = 120, arm_levels = 15, arm_segments = 14,
        arm_hidden = 57480,  // an empty horizontal arm; the vertical one follows
        door_images = 56300  // per door model four pictures (model * 4 + 1 for the front door, + 2 rear, + 3 both)
    };
    // CDS controls.headlights: values from this one up count as lights on
    enum { lights_on = 1 };

    // the empty page is what the description installs
    void draw(const Inputs& in, unsigned* out) {
        hide();
        drive(in);
        values(in);
        engine(in);
        doors_open(in);
        copy(*this, out);
    }

    // the glyph of a figure in a set of twelve: 0-9, a minus and nothing (gear sets add P, R, N, D at 12..15)
    enum { minus = 10, nothing = 11, glyph_p = 12, glyph_r = 13, glyph_n = 14, glyph_d = 15 };
    enum { gear_park = 100, gear_reverse = 101, gear_neutral = 102, gear_drive = 103 };

    static int mbar_to_psi(int mbar) {
        const int64_t scaled = int64_t(mbar) * 145038;
        return int((scaled + (scaled >= 0 ? 5000000 : -5000000)) / 10000000);
    }

    static int mbar_to_psi10(int mbar) {
        const int64_t scaled = int64_t(mbar) * 145038;
        return int((scaled + (scaled >= 0 ? 500000 : -500000)) / 1000000);
    }

    static int km_to_miles(int km) {
        const int64_t scaled = int64_t(km) * 621371;
        return int((scaled + (scaled >= 0 ? 500000 : -500000)) / 1000000);
    }

    // the value a page entry shows, as a whole number of its smallest unit
    static bool reading(const Inputs& in, unsigned shown, int& value) {
        const Reading* r = 0;
        switch (shown) {
        case kCabin: r = &in.interior10; break;
        case kWater: r = &in.water; break;
        case kOil: r = &in.oil; break;
        case kGearbox: r = &in.gearbox; break;
        case kGear: r = &in.gear; break;
        case kBattery: r = &in.battery; break;
        case kExhaust: r = &in.exhaust; break;
        case kKm: r = &in.km; break;
        case kPressure: r = &in.pressure; break;
        case kSoot: r = &in.soot; break;
        case kAsh: r = &in.ash10; break;
        case kRpm: r = &in.rpm; break;
        case kBoost:
            if (!in.map_mbar.ok() || !in.amb_mbar.ok()) return false;
            {
                const int diff = in.map_mbar.value - in.amb_mbar.value;
                value = (diff + (diff >= 0 ? 50 : -50)) / 100;
                return true;
            }
        case kBoostPsi:
            if (!in.map_mbar.ok() || !in.amb_mbar.ok()) return false;
            value = mbar_to_psi10(in.map_mbar.value - in.amb_mbar.value);
            return true;
        case kIntakeTemp: r = &in.intake_temp; break;
        case kChargeTemp: r = &in.charge_temp; break;
        case kRail: r = &in.rail; break;
        case kSpeed: r = &in.speed_kmh; break;
        case kSpeedMph:
            if (!in.speed_kmh.ok()) return false;
            value = km_to_miles(in.speed_kmh.value);
            return true;
        case kTorque: r = &in.torque_nm; break;
        case kTurboCooldown: r = &in.turbo_cooldown; break;
        case kAirFlow: r = &in.air_flow; break;
        case kPedal: r = &in.pedal; break;
        case kOilPressure:
            if (!in.oil_mbar.ok()) return false;
            value = (in.oil_mbar.value + 50) / 100;
            return true;
        case kOilPressurePsi:
            if (!in.oil_mbar.ok()) return false;
            value = mbar_to_psi(in.oil_mbar.value);
            return true;
        case kFuelTemp: r = &in.fuel_temp; break;
        case kKmMi:
            if (!in.km.ok()) return false;
            value = km_to_miles(in.km.value);
            return true;
        default:
            if (shown >= kTireP0 && shown <= kTireP3) r = &in.tire10[shown - kTireP0];
            else if (shown >= kTireT0 && shown <= kTireT3) r = &in.tire_temp[shown - kTireT0];
            else if (shown >= kTireP0Psi && shown <= kTireP3Psi) {
                const unsigned w = shown - kTireP0Psi;
                if (in.tire_mbar[w].ok()) { value = mbar_to_psi(in.tire_mbar[w].value); return true; }
                if (in.tire10[w].ok()) { value = mbar_to_psi(in.tire10[w].value * 100); return true; }
                return false;
            }
        }
        if (!r || !r->ok()) return false;
        value = r->value;
        return true;
    }

    // one value: its pill and its digit cells. Without a reading, or when it does not fit in the cells, the figures
    // are dashes (ones and decimals); a number that does fit is shown with at least one figure before the decimal point
    void value(const PlanValue& v, const Inputs& in) {
        int number = 0;
        bool ok = reading(in, v.shown, number);
        if (v.shown == kGear && ok && number >= gear_park && number <= gear_drive) {
            unsigned colour = 0;
            for (unsigned i = 0; i < v.rules; ++i)
                if (v.rule[i].at_most ? number <= v.rule[i].limit : number >= v.rule[i].limit) { colour = v.rule[i].set; break; }
            if (v.pill) this->at(v.pill) = v.pill_image;
            for (unsigned cell = 0; cell + 1 < v.cells; ++cell)
                this->at(v.first_cell + cell) = v.set[colour] + nothing;
            this->at(v.first_cell + v.cells - 1) = v.set[colour] + glyph_p + unsigned(number - gear_park);
            return;
        }
        unsigned magnitude = 0, needed = 0;
        if (ok) {
            magnitude = number < 0 ? unsigned(-number) : unsigned(number);
            needed = 1;
            for (unsigned m = magnitude; m >= 10; m /= 10) ++needed;
            if (needed < unsigned(v.decimals) + 1) needed = unsigned(v.decimals) + 1;
            if (number < 0) ++needed;
            ok = needed <= v.cells;
        }
        unsigned colour = 0;
        for (unsigned i = 0; ok && i < v.rules; ++i)
            if (v.rule[i].at_most ? number <= v.rule[i].limit : number >= v.rule[i].limit) { colour = v.rule[i].set; break; }
        if (v.pill) this->at(v.pill) = v.pill_image;
        for (unsigned i = 0; i < v.cells; ++i) {   // i counts from the last cell
            const unsigned cell = v.cells - 1 - i;
            unsigned glyph = nothing;
            if (!ok) glyph = i <= unsigned(v.decimals) ? unsigned(minus) : unsigned(nothing);
            else if (i < needed) {
                if (number < 0 && i + 1 == needed) glyph = minus;
                else { glyph = magnitude % 10; magnitude /= 10; }
            }
            this->at(v.first_cell + cell) = (int(cell) == v.point ? v.point_set[colour] : v.set[colour]) + glyph;
        }
    }

private:
    void hide() {
        if (plan.ring) {
            this->at(plan.ring) = ring_blank;
            this->at(plan.arms) = arm_hidden + 1; this->at(plan.arms + 1) = arm_hidden + 1;   // accelerating and braking point up and down
            this->at(plan.arms + 2) = arm_hidden; this->at(plan.arms + 3) = arm_hidden;
        }
        if (plan.lights_front) { this->at(plan.lights_front) = front_off; this->at(plan.lights_rear) = rear_off; }
        if (plan.dpf_pill) {
            this->at(plan.dpf_pill) = dpf_blank; this->at(plan.dpf_dot) = dot_blank;
            for (unsigned c = 0; c < 3; ++c) this->at(plan.soot + c) = soot_digits + nothing;
        }
        if (plan.doors) for (unsigned i = 0; i < 4; ++i) this->at(plan.doors + i) = door_images + 4 * i;
    }

    unsigned arm(unsigned set, int mg, int peak_mg) {
        const unsigned lit = this->level(mg, 1000, arm_segments);
        unsigned peak = this->level(peak_mg, 1000, arm_segments);
        if (peak < lit) peak = lit;
        return arms + set * arm_set + peak * (peak + 1) / 2 + lit;
    }

    void drive(const Inputs& in) {
        if (plan.ring) {
            this->at(plan.ring) = ring_image;
            const bool lat = in.lateral_mg.ok(), lon = in.longitudinal_mg.ok();
            const int right = lat ? in.lateral_mg.value : 0, accel = lon ? in.longitudinal_mg.value : 0;
            this->at(plan.arms) = arm(0, accel, in.peak_mg[0]);
            this->at(plan.arms + 1) = arm(1, -accel, in.peak_mg[1]);
            this->at(plan.arms + 2) = arm(2, right, in.peak_mg[2]);
            this->at(plan.arms + 3) = arm(3, -right, in.peak_mg[3]);
        }
        if (plan.lights_front && in.lights.ok() && in.lights.value >= lights_on) {
            this->at(plan.lights_front) = front_on; this->at(plan.lights_rear) = rear_on;
        }
    }

    void values(const Inputs& in) {
        for (unsigned i = 0; i < plan.count; ++i) value(plan.values[i], in);
    }

    // a door is open when its switch reports anything but 0; one picture per side, in both layouts
    void doors_open(const Inputs& in) {
        if (!plan.doors) return;
        for (unsigned side = 0; side < 2; ++side) {
            const unsigned state = (in.door[side].ok() && in.door[side].value != 0 ? 1u : 0u) |
                                   (in.door[2 + side].ok() && in.door[2 + side].value != 0 ? 2u : 0u);
            this->at(plan.doors + side) = door_images + 4 * side + state;
            this->at(plan.doors + 2 + side) = door_images + 4 * (2 + side) + state;
        }
    }

    // the particulate filter: a picture in the colour of its state, with the soot figures on it
    void engine(const Inputs& in) {
        if (!plan.dpf_pill) return;
        dpf::Sample s = {in.soot.ok(), double(in.soot.value), false, false, in.exhaust.ok(), double(in.exhaust.value)};
        const dpf::State state = dpf::classify(dpf::Config(), s);
        this->at(plan.dpf_pill) = dpf_pill_image;
        this->at(plan.dpf_dot) = state == dpf::DPF_UNKNOWN ? dot_gray : state >= dpf::DPF_FULL ? dot_red : dot_green;
        this->number(plan.soot, soot_digits, 3, in.soot.value, in.soot.ok());
    }
};
}
#endif
