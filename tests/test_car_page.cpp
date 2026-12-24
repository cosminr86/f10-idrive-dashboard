// host test of the car page logic: CDS text in, installed image ids out. The page is driven by a plan (the values the user
// placed with the editor); this test uses a plan of its own (test_plan.hpp) with every kind of value
#define PLATFORM_SPORT_PAGE_LAUNCH_HPP
namespace sport_page { static inline int launch(const char*) { return 0; } static inline bool alive(int) { return false; } }
#define CAR_F10_PLAN_PATH "plan.cfg"   // written by the test before the page reads it
#include "apps/car-f10/page/car.hpp"
#include "test_plan.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

using namespace sport_page;
static PlanData plan;
static SportData none;

static bool write_plan(const std::string& text) {
    FILE* f = fopen("plan.cfg", "w");
    if (!f) return false;
    fwrite(text.data(), 1, text.size(), f);
    return fclose(f) == 0;
}

// a plan file that does not add up leaves an empty plan
static bool refused(const std::string& text) {
    PlanData p;
    return write_plan(text) && !load_plan("plan.cfg", p) && !p.models && !p.count && !p.doors;
}

static std::string changed(const char* from, const char* to) {
    std::string text = test_plan_text;
    const size_t at = text.find(from);
    if (at != std::string::npos) text.replace(at, strlen(from), to);
    return text;
}

static unsigned slot(const unsigned* ids, unsigned model) { return ids[model - 200]; }

// the entry of the plan that shows something
static const PlanValue& entry(unsigned shown) {
    for (unsigned i = 0; i < plan.count; ++i) if (plan.values[i].shown == shown) return plan.values[i];
    static PlanValue nothing = {};
    return nothing;
}

// what a value shows: its figures as text ("21.5", "-3.5", "-.-" for no reading); colour is the colour set it is drawn in
static std::string shows(const unsigned* ids, unsigned shown, int* colour = 0) {
    const PlanValue& v = entry(shown);
    std::string text;
    int set = -1;
    for (unsigned i = 0; i < v.cells; ++i) {
        const unsigned id = slot(ids, v.first_cell + i);
        char glyph = '?';
        for (unsigned k = 0; k < plan_max_sets; ++k) {
            const unsigned base = int(i) == v.point ? v.point_set[k] : v.set[k];
            if (base && id >= base && id < base + 16) {
                const unsigned off = id - base;
                glyph = off < 10 ? char('0' + off) : off == 10 ? '-' : off == 11 ? ' ' : "PRND"[off - 12];
                set = int(k);
            }
        }
        if (int(i) == v.point) text += '.';
        text += glyph;
    }
    if (colour) *colour = set;
    const size_t first = text.find_first_not_of(' ');
    return first == std::string::npos ? "" : text.substr(first);
}

#define SHOWS(shown, want) (shows(ids, shown) == want)
static int colour_of(const unsigned* ids, unsigned shown) { int c = -1; shows(ids, shown, &c); return c; }

int main() {
    // a plan file that is missing, cut short or wrong is not used: the page then changes no model
    remove("plan.cfg");
    PlanData none_plan;
    CHECK(!load_plan("plan.cfg", none_plan) && !none_plan.models);
    {
        Car empty;
        CHECK(empty.count() == 0);
    }
    const std::string whole = test_plan_text;
    CHECK(refused(""));
    CHECK(refused(changed("F10PLAN 1", "F10PLAN 2")));
    CHECK(refused(whole.substr(0, whole.size() / 2)));
    CHECK(refused(whole.substr(0, whole.rfind("end "))));
    CHECK(refused(changed("end 17", "end 18")));
    CHECK(refused(changed("models 60", "models 61")));
    CHECK(refused(changed("models 60", "models 20")));         // models outside the page
    CHECK(refused(changed("doors 212", "doors 258")));
    CHECK(refused(changed("value 0 3 1 2", "value 99 3 1 2")));   // a value the page does not know
    CHECK(refused(changed("value 0 3 1 2", "value 0 9 1 2")));    // too many cells
    CHECK(refused(changed("value 0 3 1 2", "value 0 3 1 7")));    // the point outside the figures
    CHECK(refused(changed(" 216 9000 217 ", " 216 9000 9999 ")));
    CHECK(refused(changed(" 216 9000 217 ", " 216 -5 217 ")));    // not a picture number
    CHECK(write_plan(whole) && load_plan("plan.cfg", plan) && plan.models == 60 && plan.count == 17);

    Car car;
    unsigned ids[max_images], blank[max_images];
    car.blank(blank);
    CHECK(car.first() == 200 && car.count() == 60);
    // the battery is asked for every 30 s, not every second
    CHECK(car.feed(2) && !strcmp(car.feed(2)->property, "sensors.battery") && car.feed(2)->interval_ms == 30000 && car.feed(2)->quiet_ms == 30000);
    car.enter();
    car.expire(1000);
    // the request: the wheels, the gearbox oil and the gear (the DPF table is empty here)
    {
        char want[64] = {};
        FILE* f = fopen("w", "r");
        CHECK(f && fgets(want, sizeof want, f));
        if (f) fclose(f);
        unsigned long long stamp = 0;
        unsigned mask = 0;
        CHECK(sscanf(want, "%llu 250 %u", &stamp, &mask) == 2 && mask == (1u << sport::kTyre0 | 1u << sport::kTyre1 |
              1u << sport::kTyre2 | 1u << sport::kTyre3 | 1u << sport::kGearboxOil | 1u << sport::kGear));
    }
    car.select(none, ids);
    CHECK(slot(ids, plan.ring) == Board::ring_image);
    CHECK(slot(ids, plan.lights_front) == Board::front_off);
    CHECK(slot(ids, entry(kCabin).pill) == 9000 && slot(ids, entry(kBattery).pill) == 9001 && slot(ids, entry(kGear).pill) == 9002);
    CHECK(memcmp(ids, blank, car.count() * sizeof(unsigned)) == 0);   // no data = installed defaults
    // no data: dashes in the ones and the decimals, nothing else
    CHECK(SHOWS(kCabin, "-.-") && SHOWS(kWater, "-") && SHOWS(kTireP0, "-.-") && SHOWS(kTireT0, "-") && SHOWS(kGear, "-"));
    CHECK(SHOWS(kKm, "-") && SHOWS(kPressure, "-") && SHOWS(kExhaust, "-"));

    // interior temperature: tens, ones, tenths; a minus takes a cell; a figure before the point is never left out
    car.deliver(1, "{\"temperatureInterior\":21.5}", 2000);
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "21.5"));
    car.deliver(1, "{\"temperatureInterior\":-3.5}", 2100);
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "-3.5"));
    car.deliver(1, "{\"temperatureInterior\":90.1}", 2200);   // out of range: the last value stays, no dash
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "-3.5"));
    car.deliver(1, "{\"temperatureInterior\":0.4}", 2250);
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "0.4"));
    car.deliver(1, "{\"temperatureInterior\":-25.5}", 2260);   // minus and three figures do not fit in three cells: dashes
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "-.-"));
    car.deliver(1, "{\"temperatureInterior\":21.5}", 2270);

    // tyres: 2.3 white, 1.9 in the second colour, none dashes
    car.tire(0, 23, 2000);
    car.tire(1, 19, 2000);
    car.select(none, ids);
    CHECK(SHOWS(kTireP0, "2.3") && colour_of(ids, kTireP0) == 0);
    CHECK(SHOWS(kTireP1, "1.9") && colour_of(ids, kTireP1) == 1);
    CHECK(SHOWS(kTireP2, "-.-"));
    car.tire(1, 20, 2100);   // exactly 2.0 bar is not low
    car.select(none, ids);
    CHECK(SHOWS(kTireP1, "2.0") && colour_of(ids, kTireP1) == 0);
    car.tire_temperature(0, 9, 2000);
    car.tire_temperature(3, -4, 2000);
    car.select(none, ids);
    CHECK(SHOWS(kTireT0, "9") && SHOWS(kTireT3, "-4") && SHOWS(kTireT1, "-"));
    // lights
    car.deliver(3, "{\"headlights\":0}", 2300);
    car.select(none, ids);
    CHECK(slot(ids, plan.lights_front) == Board::front_off);
    car.deliver(3, "{\"headlights\":1}", 2400);
    car.select(none, ids);
    CHECK(slot(ids, plan.lights_front) == Board::front_on && slot(ids, plan.lights_rear) == Board::rear_on);

    // G: 3.4335 m/s2 lateral (right) = 0.35 g, longitudinal -1.9614 = braking 0.20 g
    const unsigned arm_accel = plan.arms, arm_brake = plan.arms + 1, arm_right = plan.arms + 2, arm_left = plan.arms + 3;
    car.deliver(4, "{\"acceleration\":{\"lateral\":3.43,\"longitudinal\":-1.96}}", 2500);
    car.select(none, ids);
    // level 5 with its peak at 5: peak * (peak + 1) / 2 + level = 15 + 5; braking 3 -> 6 + 3
    CHECK(slot(ids, arm_right) == Board::arms + 2 * Board::arm_set + 20);
    CHECK(slot(ids, arm_left) == Board::arms + 3 * Board::arm_set);
    CHECK(slot(ids, arm_brake) == Board::arms + 1 * Board::arm_set + 9);
    CHECK(slot(ids, arm_accel) == Board::arms);
    car.deliver(4, "garbage", 2600);
    car.select(none, ids);
    CHECK(slot(ids, arm_right) == Board::arms + 2 * Board::arm_set + 15);   // peak 5 stays, nothing lit

    // a weaker push leaves the peak where it was: level 2, peak 5
    car.deliver(4, "{\"acceleration\":{\"lateral\":1.4,\"longitudinal\":0}}", 2700);
    car.select(none, ids);
    CHECK(slot(ids, arm_right) == Board::arms + 2 * Board::arm_set + 15 + 2);
    CHECK(slot(ids, arm_brake) == Board::arms + 1 * Board::arm_set + 6);
    car.enter();   // peaks outlive a visit
    car.deliver(4, "{\"acceleration\":{\"lateral\":0,\"longitudinal\":0}}", 2800);
    car.select(none, ids);
    CHECK(slot(ids, arm_right) == Board::arms + 2 * Board::arm_set + 15);

    // a long silence: the lights keep the last state the car reported, and so do the numbers
    car.deliver(3, "{\"headlights\":1}", 2850);
    car.expire(2400 + 600000);
    car.select(none, ids);
    CHECK(SHOWS(kCabin, "21.5"));
    CHECK(slot(ids, plan.lights_front) == Board::front_on);
    car.deliver(3, "{\"headlights\":x}", 2900);   // cannot be read: stays on
    car.select(none, ids);
    CHECK(slot(ids, plan.lights_front) == Board::front_on);
    car.deliver(3, "{\"headlights\":0}", 3000);
    car.select(none, ids);
    CHECK(slot(ids, plan.lights_front) == Board::front_off);

    // water, oil, battery and the rest of the values at the side of the car
    car.deliver(0, "{\"temperature\":{\"engine\":90,\"oil\":98}}", 20000);
    car.deliver(2, "{\"battery\":87}", 20000);
    car.select(none, ids);
    CHECK(SHOWS(kWater, "90") && SHOWS(kOil, "98") && SHOWS(kBattery, "87"));
    CHECK(colour_of(ids, kWater) == 0 && colour_of(ids, kOil) == 0 && colour_of(ids, kBattery) == 0);
    // gearbox oil: nothing yet, then 88 white, 49 blue, 115 red
    CHECK(SHOWS(kGearbox, "-"));
    car.gearbox(88, 20000);
    car.select(none, ids);
    CHECK(SHOWS(kGearbox, "88") && colour_of(ids, kGearbox) == 0);
    car.gearbox(49, 20010);
    car.select(none, ids);
    CHECK(SHOWS(kGearbox, "49") && colour_of(ids, kGearbox) == 1);
    car.gearbox(115, 20020);
    car.select(none, ids);
    CHECK(SHOWS(kGearbox, "115") && colour_of(ids, kGearbox) == 2);
    car.gearbox(300, 20030);   // out of range: the last value (115) stays
    car.select(none, ids);
    CHECK(SHOWS(kGearbox, "115"));
    car.gearbox(88, 20040);
    // battery colours: 87 white, 74 amber (set 2), 59 red (set 1)
    car.deliver(2, "{\"battery\":74}", 20200);
    car.select(none, ids);
    CHECK(SHOWS(kBattery, "74") && colour_of(ids, kBattery) == 2);
    car.deliver(2, "{\"battery\":59}", 20300);
    car.select(none, ids);
    CHECK(SHOWS(kBattery, "59") && colour_of(ids, kBattery) == 1);
    car.deliver(2, "{\"battery\":100}", 20350);
    car.select(none, ids);
    CHECK(SHOWS(kBattery, "100") && colour_of(ids, kBattery) == 0);
    car.deliver(2, "{\"battery\":87}", 20400);
    // water and oil: 90/98 white; 55 cold = blue; 105 water or 130 oil = red
    car.select(none, ids);
    CHECK(colour_of(ids, kWater) == 0 && colour_of(ids, kOil) == 0);
    car.deliver(0, "{\"temperature\":{\"engine\":55,\"oil\":59}}", 20500);
    car.select(none, ids);
    CHECK(SHOWS(kWater, "55") && colour_of(ids, kWater) == 1 && SHOWS(kOil, "59") && colour_of(ids, kOil) == 1);
    car.deliver(0, "{\"temperature\":{\"engine\":105,\"oil\":129}}", 20600);
    car.select(none, ids);
    CHECK(SHOWS(kWater, "105") && colour_of(ids, kWater) == 2 && SHOWS(kOil, "129") && colour_of(ids, kOil) == 0);
    car.deliver(0, "{\"temperature\":{\"engine\":104,\"oil\":130}}", 20700);
    car.select(none, ids);
    CHECK(colour_of(ids, kWater) == 0 && SHOWS(kOil, "130") && colour_of(ids, kOil) == 2);
    car.deliver(0, "{\"temperature\":{\"engine\":90,\"oil\":98}}", 20800);
    car.select(none, ids);
    CHECK(slot(ids, plan.dpf_dot) == Board::dot_gray);                             // no DPF data yet
    car.deliver(0, "{\"temperature\":{\"engine\":91}}", 20100);                      // oil missing: the oil keeps its last value
    car.select(none, ids);
    CHECK(SHOWS(kWater, "91") && SHOWS(kOil, "98"));
    car.deliver(0, "{\"temperature\":{\"engine\":9x}}", 20150);                     // broken: nothing changes, no dashes
    car.select(none, ids);
    CHECK(SHOWS(kWater, "91") && SHOWS(kOil, "98"));
    // doors: one picture per side and layout (none, front, rear, both)
    const unsigned doors = plan.doors;
    CHECK(slot(ids, doors) == Board::door_images && slot(ids, doors + 1) == Board::door_images + 4);
    CHECK(slot(ids, doors + 2) == Board::door_images + 8 && slot(ids, doors + 3) == Board::door_images + 12);
    car.deliver(5, "{\"doors\":{\"driver\":1,\"passenger\":0,\"driverRear\":0,\"passengerRear\":0}}", 21000);
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images + 1 && slot(ids, doors + 2) == Board::door_images + 8 + 1);
    CHECK(slot(ids, doors + 1) == Board::door_images + 4 && slot(ids, doors + 3) == Board::door_images + 12);
    car.deliver(5, "{\"doors\":{\"driver\":0,\"passenger\":2,\"driverRear\":1,\"passengerRear\":1}}", 21100);
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images + 2 && slot(ids, doors + 1) == Board::door_images + 4 + 3);
    CHECK(slot(ids, doors + 3) == Board::door_images + 12 + 3);
    car.deliver(5, "{\"doors\":{\"driver\":0,\"passenger\":0}}", 21200);          // rear doors missing: counted closed
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images && slot(ids, doors + 1) == Board::door_images + 4);
    car.deliver(5, "{\"doors\":{\"driver\":1,\"passenger\":0,\"driverRear\":0,\"passengerRear\":0}}", 21300);
    car.deliver(5, "{\"doors\":{\"driver\":0,\"passenger\":x}}", 21350);          // cannot be read: nothing changes
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images + 1);
    car.expire(600000);                                            // open for minutes with no news: it stays open
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images + 1 && slot(ids, doors + 2) == Board::door_images + 8 + 1);
    car.deliver(5, "{\"doors\":{\"driver\":0,\"passenger\":0,\"driverRear\":0,\"passengerRear\":0}}", 600100);
    car.select(none, ids);
    CHECK(slot(ids, doors) == Board::door_images && slot(ids, doors + 2) == Board::door_images + 8);
    // the gear: a dash by default, the figure the gearbox reports (0 to 9), a dash for anything that does not fit
    car.enter();
    car.select(none, ids);
    CHECK(SHOWS(kGear, "-"));
    car.gear(6, 2000);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "6"));
    car.gear(0, 2100);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "0"));
    car.gear(12, 2200);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "-"));
    car.gear_symbol('P', 2210);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "P"));
    car.gear_symbol('R', 2220);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "R"));
    car.gear_symbol('N', 2230);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "N"));
    car.gear_symbol('D', 2240);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "D"));
    // the km since the regeneration: shown as they are, a dash when they do not fit in the cells
    car.km(123, 2000);
    car.select(none, ids);
    CHECK(SHOWS(kKm, "123"));
    car.km(1234, 2100);
    car.select(none, ids);
    CHECK(SHOWS(kKm, "-"));
    car.km(0, 2200);
    car.select(none, ids);
    CHECK(SHOWS(kKm, "0"));

    // the record of the reader: wheels (pressure and temperature), the DPF values, gearbox and gear reach the page
    car.enter();
    const uint64_t t = page_runtime::now_ms();
    {
        long long age[sport::kCount];
        int val[sport::kCount];
        for (int i = 0; i < sport::kCount; ++i) { age[i] = -1; val[i] = 0; }
        age[sport::kSoot] = 0; val[sport::kSoot] = 18;
        age[sport::kKm] = 0; val[sport::kKm] = 123;
        age[sport::kExhaust] = 0; val[sport::kExhaust] = 250;
        age[sport::kPressure] = 0; val[sport::kPressure] = 19;
        age[sport::kTyre0] = 0; val[sport::kTyre0] = sport::packTyre(0, 9, 3475);
        age[sport::kTyre1] = 200; val[sport::kTyre1] = sport::packTyre(1, 7, 3475);
        age[sport::kTyre2] = 400; val[sport::kTyre2] = sport::packTyre(2, 8, 3425);
        age[sport::kTyre3] = 300; val[sport::kTyre3] = sport::packTyre(3, 8, 3450);
        age[sport::kGearboxOil] = 100; val[sport::kGearboxOil] = 48;
        age[sport::kGear] = 0; val[sport::kGear] = 6;
        FILE* f = fopen("d", "w");
        fprintf(f, "C1 %llu", (unsigned long long)(t + 500));
        for (int i = 0; i < sport::kCount; ++i) fprintf(f, " %lld %d", age[i], val[i]);
        fputc('\n', f);
        fclose(f);
    }
    car.expire(t + 1000);
    car.select(none, ids);
    CHECK(SHOWS(kTireP0, "2.5") && SHOWS(kTireP1, "2.5") && SHOWS(kTireP2, "2.4") && SHOWS(kTireP3, "2.5"));   // 3.475 absolute: 2.5
    CHECK(SHOWS(kTireT0, "9") && SHOWS(kTireT1, "7") && SHOWS(kTireT2, "8") && SHOWS(kTireT3, "8"));
    CHECK(SHOWS(kKm, "123") && SHOWS(kExhaust, "250") && SHOWS(kPressure, "19"));
    CHECK(SHOWS(kGear, "6"));
    CHECK(SHOWS(kGearbox, "48") && colour_of(ids, kGearbox) == 1);   // 48 C, cold
    // a pressure below the atmosphere is no pressure: the wheel keeps what it showed
    {
        FILE* f = fopen("d", "w");
        fprintf(f, "C1 %llu", (unsigned long long)(t + 600));
        for (int i = 0; i < sport::kCount; ++i)
            fprintf(f, " %d %d", i == sport::kTyre0 ? 0 : -1, i == sport::kTyre0 ? sport::packTyre(2, 8, 950) : 0);
        fputc('\n', f);
        fclose(f);
    }
    car.expire(t + 1100);
    car.select(none, ids);
    CHECK(SHOWS(kTireP2, "2.4"));
    car.expire(t + 5000);   // no news for a while: everything stays on the screen
    car.select(none, ids);
    CHECK(SHOWS(kGear, "6") && SHOWS(kGearbox, "48") && SHOWS(kKm, "123"));
    car.expire(t + 4000000);   // and for as long as the page is loaded: the gear, the oil, the wheels, the DPF never go dark
    car.select(none, ids);
    CHECK(SHOWS(kGear, "6") && SHOWS(kGearbox, "48") && SHOWS(kTireP0, "2.5") && SHOWS(kExhaust, "250"));
    // a record that is not ours, or too old for this visit, changes nothing
    {
        FILE* f = fopen("d", "w");
        fputs("S2 1 2 3 4 5 6 7 8\n", f);
        fclose(f);
    }
    car.enter();
    car.expire(t + 6000);
    car.select(none, ids);
    CHECK(SHOWS(kGear, "6") && SHOWS(kTireP0, "2.5"));   // the last values survive a new visit
    car.enter();
    car.select(none, ids);
    CHECK(slot(ids, plan.ring) == Board::ring_image);
    {   // the battery arrives only every 30 s: the last value stays on the screen, however long the news is missing
        Car slow;
        unsigned seen[max_images];
        slow.enter();
        slow.deliver(2, "{\"battery\":87}", 5000);
        slow.expire(5000 + 120000);
        slow.select(none, seen);
        CHECK(shows(seen, kBattery) == "87");
        slow.expire(5000 + 200000);
        slow.select(none, seen);
        CHECK(shows(seen, kBattery) == "87");
    }
    {   // UK imperial conversions, unlocked N47 engine metrics, turbo cooldown and smart plan-driven demand filtering
        const char* const extra_plan =
            "F10PLAN 1\n"
            "models 27\n"
            "ring 0\narms 0\nlights_front 200\nlights_rear 201\ndpf_pill 0\ndpf_dot 0\nsoot 0\ndoors 202\n"
            "value 20 3 1 2 0 0 206 1000 0 0 0 0 1100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 37 3 1 2 0 0 209 1000 0 0 0 0 1100 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 19 4 0 -1 0 0 212 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 26 3 0 -1 0 0 216 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 31 2 0 -1 0 0 219 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 35 3 0 -1 0 0 221 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "value 36 3 0 -1 0 0 224 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
            "end 7\n";
        CHECK(write_plan(extra_plan) && load_plan("plan.cfg", plan));
        Car uk;
        uk.enter();
        uk.expire(1000);
        // Only tyres (for kTireP0Psi) exist without a DPF DID table; gearbox, gear and DPF are NOT polled!
        char want[64] = {};
        FILE* wf = fopen("w", "r");
        CHECK(wf && fgets(want, sizeof want, wf));
        if (wf) fclose(wf);
        unsigned long long wstamp = 0;
        unsigned wmask = 0;
        CHECK(sscanf(want, "%llu 250 %u", &wstamp, &wmask) == 2 &&
              wmask == (1u << sport::kTyre0 | 1u << sport::kTyre1 | 1u << sport::kTyre2 | 1u << sport::kTyre3));

        uk.tire_millibar(0, 2400, 2000);          // 2.40 bar -> 35 psi
        uk.km(123, 2000);                         // 123 km -> 76 mi
        uk.speed(87, 2000);                       // 87 km/h -> 54 mph
        uk.boost_mbar(2400, 1000, 2000);          // 1.4 bar -> 20.3 psi
        uk.rpm(3500, 2000);
        uk.torque(380, 2000);
        for (unsigned at = 4000; at <= 32000; at += 2000) uk.rpm(3500, at);   // 30 s of pulling -> 40 s turbo cooldown
        unsigned uk_ids[max_images];
        uk.select(none, uk_ids);
        CHECK(shows(uk_ids, kTireP0Psi) == "35");
        CHECK(shows(uk_ids, kKmMi) == "76");
        CHECK(shows(uk_ids, kSpeedMph) == "54");
        CHECK(shows(uk_ids, kBoost) == "1.4");
        CHECK(shows(uk_ids, kBoostPsi) == "20.3");
        CHECK(shows(uk_ids, kRpm) == "3500");
        CHECK(shows(uk_ids, kTurboCooldown) == "40");
        uk.rpm(830, 47000);
        uk.torque(25, 47000);                     // 15 s idling -> cools to 25 s
        uk.select(none, uk_ids);
        CHECK(shows(uk_ids, kTurboCooldown) == "25");
        uk.rpm(3500, 647000);                     // the page was closed for 10 minutes: no more than 10 s of pulling
        uk.torque(380, 647000);
        uk.select(none, uk_ids);
        CHECK(atoi(shows(uk_ids, kTurboCooldown).c_str()) <= 25);
    }
    {   // the page reads one record many times: the turbo estimate must not move until there is a newer reading
        CHECK(write_plan("F10PLAN 1\nmodels 2\nring 0\narms 0\nlights_front 0\nlights_rear 0\ndpf_pill 0\ndpf_dot 0\n"
                         "soot 0\ndoors 0\n"
                         "value 26 2 0 -1 0 0 200 1200 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\nend 1\n"));
        Car once;
        once.enter();
        const uint64_t start = page_runtime::now_ms();
        FILE* f = fopen("d", "w");
        fprintf(f, "C1 %llu", (unsigned long long)(start + 1000));
        for (int i = 0; i < sport::kCount; ++i)
            fprintf(f, " %d %d", i == sport::kRpm ? 500 : i == sport::kTorque ? 0 : -1,
                    i == sport::kRpm ? 3500 : i == sport::kTorque ? 380 : 0);
        fputc('\n', f);
        fclose(f);
        for (unsigned i = 0; i < 200; ++i) once.expire(start + 1000 + 10 * i);
        unsigned seen[max_images];
        once.select(none, seen);
        CHECK(atoi(shows(seen, kTurboCooldown).c_str()) <= 1);
    }
    {   // a gear code that gear_map does not know is not shown, whatever its number: 100 to 103 are the letters
        const dpf_dids::Table unmapped;
        CHECK(unmapped.mapGear(6) == 6 && unmapped.mapGear(100) == -1 && unmapped.mapGear(103) == -1 &&
              unmapped.mapGear(255) == -1);
    }
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(".", "libCarF10.so", "w", "d", "l", "p", "r", "CAR");
