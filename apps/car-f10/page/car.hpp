// SPDX-License-Identifier: GPL-3.0-only
// one page: the car with its tyres, interior temperature and lights, and at its side the G circle and the engine values
#ifndef APPS_CAR_F10_PAGE_CAR_HPP
#define APPS_CAR_F10_PAGE_CAR_HPP
#include "apps/car-f10/page/models.hpp"
#include "apps/car-f10/page/plan_file.hpp"
#include "apps/car-f10/reader/wire.hpp"
#include "apps/car-f10/dids.hpp"
#include "platform/sport-page/launch.hpp"
#include "platform/sport-page/launch.hpp"
#include "platform/sport-page/screen.hpp"
#include "platform/sport-page/session.hpp"
#include "platform/sport-page/value.hpp"

#ifndef CAR_F10_PLAN_PATH
#define CAR_F10_PLAN_PATH "/var/opt/hmi/data/rw/Plugins/CarF10/plan.cfg"
#endif

namespace sport_page {
class Car : public Screen {
public:
    // the plan is read here: the page asks for the models before the first visit
    Car() : live_(), loaded_(false), reader_(0), starts_(0), launches_(0), was_running_(false), asked_ms_(0), entered_ms_(0) {
        load_plan(CAR_F10_PLAN_PATH, plan_);
    }
    unsigned first() const { return plan_first; }
    unsigned count() const { return plan_.models; }
    unsigned readings() const { return 0; }

    const Feed* feed(unsigned i) const {
        static const Feed specs[] = {
            {"engine.temperature", 1000, 2000, true}, {"sensors.temperatureInterior", 1000, 2000, true},
            {"sensors.battery", 30000, 30000, true}, {"controls.headlights", 500, 2000, true},
            {"driving.acceleration", 100, 500, true}, {"sensors.doors", 500, 2000, true}
        };
        return i < 6 ? specs + i : 0;
    }

    void enter() {
        // the peaks of G and the last known numbers (temperatures, pressures, gear, battery, DPF) last until the page is unloaded:
        // a value that gets no news stays on the screen, it never turns into a dash
        Inputs fresh = live_;
        fresh.lateral_mg = fresh.longitudinal_mg = fresh.lights = Reading();
        for (unsigned i = 0; i < 4; ++i) fresh.door[i] = Reading();
        live_ = fresh;
        starts_ = launches_ = 0;
        was_running_ = false;
        asked_ms_ = 0;
        entered_ms_ = page_runtime::now_ms();
        if (!loaded_) loaded_ = table_.load(DPF_F10_DIDS_PATH);
        if (!plan_.models) page_runtime::log(files.page_log, "plan.cfg is missing or not valid: install the app again");
    }

    void expire(uint64_t now_ms) {
        // only the acceleration goes when its stream stops. The lights and the doors are reported when they change, so a
        // door that stays open sends nothing more: they keep the last reported state. The numbers (cabin, coolant, oil,
        // battery, gearbox oil, gear, wheels, DPF) keep their last value too and are never blanked or turned into a dash.
        Reading* all[] = {&live_.lateral_mg, &live_.longitudinal_mg};
        for (unsigned i = 0; i < 2; ++i)
            if (all[i]->stamp > now_ms || now_ms - all[i]->stamp > 1500) *all[i] = Reading();
        ask(now_ms, wanted());
        collect(now_ms);
    }

    void deliver(unsigned i, const char* text, uint64_t ms) {
        if (!ms) text = 0;
        int64_t n;
        switch (i) {
        case 0: {
            Sample t[5] = {};
            const bool ok = text && cds::accept(coolant, text, t, ms);
            if (ok && t[coolant].stamp) live_.water.set(t[coolant].value, ms);
            if (ok && t[oil].stamp) live_.oil.set(t[oil].value, ms);
            break;
        }
        case 1:
            if (cds::thousandths(text, "temperatureInterior", 0, n) && n >= -60000 && n <= 90000)
                live_.interior10.set(int((n + (n < 0 ? -50 : 50)) / 100), ms);
            break;
        case 2:
            if (cds::thousandths(text, "battery", 0, n) && n >= 0 && n <= 100000 && !(n % 1000))
                live_.battery.set(int(n / 1000), ms);
            break;
        case 3:
            if (cds::thousandths(text, "headlights", 0, n) && n >= 0 && n <= 1000000 && !(n % 1000))
                live_.lights.set(int(n / 1000), ms);
            break;
        case 4:
            axis(0, text, ms);
            axis(1, text, ms);
            peak(0, live_.longitudinal_mg);
            peak(1, live_.longitudinal_mg, true);
            peak(2, live_.lateral_mg);
            peak(3, live_.lateral_mg, true);
            break;
        case 5: {   // {"doors":{"driver":0,"passenger":0,"driverRear":0,"passengerRear":0}}
            static const char* const members[4] = {"driver", "passenger", "driverRear", "passengerRear"};
            Reading doors[4];
            bool readable = false;
            for (unsigned d = 0; d < 4; ++d) {
                doors[d] = Reading();
                if (cds::thousandths(text, "doors", members[d], n) && n >= 0 && n <= 65535000 && !(n % 1000)) {
                    doors[d].set(int(n / 1000), ms);
                    readable = true;
                }
            }
            // a reply that cannot be read changes nothing
            for (unsigned d = 0; readable && d < 4; ++d) live_.door[d] = doors[d];
            break;
        }
        }
    }

    // the tyre pressure of one wheel, as gauge pressure in tenths of a bar
    void tire(unsigned wheel, int tenths, uint64_t ms) {
        if (wheel < 4 && ms && tenths >= 0 && tenths <= 99) live_.tire10[wheel].set(tenths, ms);
    }

    // the temperature of one wheel in degrees C
    void tire_temperature(unsigned wheel, int celsius, uint64_t ms) {
        if (wheel < 4 && ms && celsius >= -40 && celsius <= 120) live_.tire_temp[wheel].set(celsius, ms);
    }

    // the km since the last regeneration of the particulate filter
    void km(int value, uint64_t ms) {
        if (ms && value >= 0 && value <= 99999) live_.km.set(value, ms);
    }

    // the gearbox oil temperature in degrees C
    void gearbox(int celsius, uint64_t ms) {
        if (ms && celsius >= -40 && celsius <= 215) live_.gearbox.set(celsius, ms);
    }

    // the gear the gearbox reports, 0 to 99 (the page shows 0 to 9)
    void gear(int value, uint64_t ms) {
        if (ms && value >= 0 && value <= 99) live_.gear.set(value, ms);
    }

    void select(const SportData&, unsigned* ids) { Board(plan_).draw(live_, ids); }
    void blank(unsigned* ids) { Board(plan_).draw(Inputs(), ids); }

private:
    enum { retry_ms = 6500, slow_retry_ms = 30000, fast_starts = 3, good_run_ms = 60000 };
    // the wheel units report absolute pressure (3.4 bar absolute is the 2.4 on the gauge); the NBT menu shows 2.4
    enum { atmosphere_mbar = 1000 };
    dpf_dids::Table table_;
    PlanData plan_;
    Inputs live_;
    bool loaded_;
    pid_t reader_;
    unsigned starts_, launches_;   // starts since the last good run, and all the starts of this visit
    bool was_running_;
    uint64_t asked_ms_, entered_ms_;

    // lateral to the right and longitudinal under acceleration are positive; CDS gives m/s^2
    void axis(unsigned i, const char* text, uint64_t ms) {
        const int gravity_mm_s2 = 9807;
        int64_t raw;
        Reading& target = i ? live_.longitudinal_mg : live_.lateral_mg;
        target = Reading();
        if (!cds::thousandths(text, "acceleration", i ? "longitudinal" : "lateral", raw) ||
            raw < -2 * gravity_mm_s2 || raw > 2 * gravity_mm_s2) return;
        const int magnitude = (abs(int(raw)) * 1000 + gravity_mm_s2 / 2) / gravity_mm_s2;
        target.set(raw < 0 ? -magnitude : magnitude, ms);
    }

    void peak(unsigned slot, const Reading& axis, bool negative = false) {
        if (!axis.ok()) return;
        const int mg = negative ? -axis.value : axis.value;
        if (mg > live_.peak_mg[slot]) live_.peak_mg[slot] = mg;
    }

    // the reader is started again whenever it is gone: after a restart quickly (6.5 s) for the first three, then every 30 s;
    // a run of a minute counts as good and starts the count again. The page log says when it started and when it was gone.
    void ask(uint64_t now_ms, unsigned mask) {
        const bool running = alive(reader_);
        if (running && starts_ && now_ms - asked_ms_ >= good_run_ms) starts_ = 0;
        if (was_running_ && !running) {
            char message[64];
            snprintf(message, sizeof message, "reader gone after %us", unsigned((now_ms - asked_ms_) / 1000));
            page_runtime::log(files.page_log, message);
        }
        was_running_ = running;
        char line[40];
        const int size = snprintf(line, sizeof line, "%llu 250 %u\n", (unsigned long long)now_ms, mask);
        if (!publish(files.want, files.want_tmp, line, size)) {
            unlink(files.want);
            return;
        }
        if (running || (starts_ && recent(now_ms, asked_ms_, starts_ < fast_starts ? retry_ms : slow_retry_ms))) return;
        ++starts_;
        ++launches_;
        asked_ms_ = now_ms;
        reader_ = launch(files.reader);
        was_running_ = reader_ > 1;
        char message[64];
        snprintf(message, sizeof message, "reader start #%u (%u since the last good run) pid=%d", launches_, starts_, int(reader_));
        page_runtime::log(files.page_log, message);
    }

    // what the reader is asked for: the DPF values from the identifier table (soot, km since the regeneration, exhaust, pressure),
    // the four wheels, the gearbox oil and the gear
    unsigned wanted() const {
        unsigned mask = table_.mask();
        for (unsigned m = sport::kTyre0; m <= sport::kGear; ++m) mask |= 1u << m;
        return mask;
    }

    // the record is longer than the DPF one: the page reads it whole
    static bool readLine(char (&line)[256]) {
        const int fd = open_record(files.did);
        if (fd < 0) return false;
        const ssize_t count = read(fd, line, sizeof line);
        close(fd);
        if (count < 2 || count >= (ssize_t)sizeof line || line[count-1] != '\n' || memchr(line, 0, count)) return false;
        line[count] = 0;
        return true;
    }

    void take(unsigned metric, int value, uint64_t ms) {
        switch (metric) {
        case sport::kSoot: live_.soot.set(value, ms); break;
        case sport::kExhaust: live_.exhaust.set(value, ms); break;
        case sport::kPressure: live_.pressure.set(value, ms); break;
        case sport::kKm: km(value, ms); break;
        case sport::kTyre0: case sport::kTyre1: case sport::kTyre2: case sport::kTyre3: {
            const int gauge = int(sport::tyreMillibar(value)) - atmosphere_mbar;   // tenths of a bar, rounded
            tire(sport::tyrePosition(value), gauge < 0 ? -1 : (gauge + 50) / 100, ms);
            tire_temperature(sport::tyrePosition(value), sport::tyreCelsius(value), ms);
            break;
        }
        case sport::kGearboxOil: gearbox(value, ms); break;
        case sport::kGear: gear(value, ms); break;
        default: break;
        }
    }

    void collect(uint64_t now_ms) {
        char line[256];
        sport::Record record;
        if (readLine(line) && sport::parseRecord(line, record) && record.newest) {
            for (unsigned i = 0; i < unsigned(sport::kCount); ++i) {
                if (!record.has(i) || record.time(i) <= 0) continue;
                const uint64_t ms = uint64_t(record.time(i));
                if (ms < entered_ms_ || ms > now_ms) continue;
                take(i, record.value[i], ms);
            }
        }
    }
};
}
#endif
