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
    Car() : live_(), loaded_(false), reader_(0), starts_(0), launches_(0), was_running_(false), asked_ms_(0), entered_ms_(0),
            turbo_heat_ms_(0), turbo_last_ms_(0),
            turbo_seen_ms_(0), turbo_known_(false) {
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
        if (wheel < 4 && ms && tenths >= 0 && tenths <= 99) {
            live_.tire10[wheel].set(tenths, ms);
            live_.tire_mbar[wheel].set(tenths * 100, ms);
        }
    }

    // the tyre pressure of one wheel in gauge millibars (for exact bar and psi rounding)
    void tire_millibar(unsigned wheel, int gauge_mbar, uint64_t ms) {
        if (wheel < 4 && ms && gauge_mbar >= 0 && gauge_mbar <= 9900) {
            live_.tire10[wheel].set((gauge_mbar + 50) / 100, ms);
            live_.tire_mbar[wheel].set(gauge_mbar, ms);
        }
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

    // the gear the gearbox reports (0..255 raw, mapped through dpf-dids.cfg gear_map, or 100..103 for P/R/N/D)
    void gear(int value, uint64_t ms) {
        if (!ms || value < 0 || value > 255) return;
        const int mapped = table_.mapGear(value);
        if ((mapped >= 0 && mapped <= 99) || (mapped >= Board::gear_park && mapped <= Board::gear_drive))
            live_.gear.set(mapped, ms);
    }

    void gear_symbol(char symbol, uint64_t ms) {
        if (!ms) return;
        int code = -1;
        if (symbol == 'P' || symbol == 'p') code = Board::gear_park;
        else if (symbol == 'R' || symbol == 'r') code = Board::gear_reverse;
        else if (symbol == 'N' || symbol == 'n') code = Board::gear_neutral;
        else if (symbol == 'D' || symbol == 'd') code = Board::gear_drive;
        if (code >= 0) live_.gear.set(code, ms);
    }

    void rpm(int value, uint64_t ms) {
        if (ms && value >= 0 && value <= 9000) {
            live_.rpm.set(value, ms);
            update_turbo(ms);
        }
    }

    void torque(int nm, uint64_t ms) {
        if (ms && nm >= -500 && nm <= 2000) {
            live_.torque_nm.set(nm, ms);
            update_turbo(ms);
        }
    }

    void boost_mbar(int map_val, int amb_val, uint64_t ms) {
        if (ms && map_val >= 0 && map_val <= 9999 && amb_val >= 300 && amb_val <= 2000) {
            live_.map_mbar.set(map_val, ms);
            live_.amb_mbar.set(amb_val, ms);
        }
    }

    void speed(int kmh, uint64_t ms) {
        if (ms && kmh >= 0 && kmh <= 400) live_.speed_kmh.set(kmh, ms);
    }

    void oil_pressure_mbar(int mbar, uint64_t ms) {
        if (ms && mbar >= 0 && mbar <= 20000) live_.oil_mbar.set(mbar, ms);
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
    int64_t turbo_heat_ms_;
    uint64_t turbo_last_ms_;
    uint64_t turbo_seen_ms_;   // how long the engine has been watched without a gap
    bool turbo_known_;

    // An estimate of how long to idle before switching off, from engine speed and torque only: nothing in the car
    // reports it, and what happens while the page is closed is not seen. The page reads the same record many times and
    // the two values have different times, so only a value newer than the last one counts. After a gap (page closed,
    // reader restarted) the engine may have cooled all the time, but it is not assumed to have pulled all the time.
    // A zero right after opening would be a guess: the value stays a dash until a pull has been seen, or until the engine
    // has been watched for as long as the longest cool-down (90 s)
    void update_turbo(uint64_t ms) {
        if (!live_.rpm.ok() || !live_.torque_nm.ok() || ms <= turbo_last_ms_) return;
        if (turbo_last_ms_) {
            uint64_t dt = ms - turbo_last_ms_;
            if (dt > 30000) {
                turbo_seen_ms_ = 0;
                turbo_known_ = false;
            } else {
                turbo_seen_ms_ += dt;
            }
            if (dt > 300000) dt = 300000;
            const uint64_t pull = dt > 10000 ? 10000 : dt;
            const int rpm_above = live_.rpm.value > 1000 ? live_.rpm.value - 1000 : 0;
            const int torque_pos = live_.torque_nm.value > 0 ? live_.torque_nm.value : 0;
            int64_t load_pm = (int64_t(rpm_above) * int64_t(torque_pos)) / 1200;
            if (load_pm > 1000) load_pm = 1000;
            if (load_pm >= 350) {
                turbo_heat_ms_ += (int64_t(pull) * (load_pm - 350) * 3) / 1000;
                if (turbo_heat_ms_ > 90000) turbo_heat_ms_ = 90000;
            } else if (load_pm < 150) {
                turbo_heat_ms_ -= int64_t(dt);
                if (turbo_heat_ms_ < 0) turbo_heat_ms_ = 0;
            } else {
                turbo_heat_ms_ -= (int64_t(dt) * 3) / 10;
                if (turbo_heat_ms_ < 0) turbo_heat_ms_ = 0;
            }
        }
        turbo_last_ms_ = ms;
        if (turbo_heat_ms_ > 0 || turbo_seen_ms_ >= 90000) turbo_known_ = true;
        if (turbo_known_) live_.turbo_cooldown.set(int((turbo_heat_ms_ + 500) / 1000), ms);
        else live_.turbo_cooldown = Reading();
    }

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
        if (!mask) {
            unlink(files.want);
            return;
        }
        char line[48];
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

    // what the reader is asked for: only the metrics actually placed on the active layout (plan.cfg), filtered by configured DDE DIDs
    unsigned wanted() const {
        if (!plan_.models) return 0;
        unsigned need = 0;
        if (plan_.dpf_pill) need |= (1u << sport::kSoot) | (1u << sport::kExhaust);
        for (unsigned i = 0; i < plan_.count; ++i) {
            switch (plan_.values[i].shown) {
            case kGearbox: need |= 1u << sport::kGearboxOil; break;
            case kGear: need |= 1u << sport::kGear; break;
            case kSoot: need |= 1u << sport::kSoot; break;
            case kKm: case kKmMi: need |= 1u << sport::kKm; break;
            case kExhaust: need |= 1u << sport::kExhaust; break;
            case kPressure: need |= 1u << sport::kPressure; break;
            case kAsh: need |= 1u << sport::kAsh; break;
            case kRpm: need |= 1u << sport::kRpm; break;
            case kBoost: case kBoostPsi: need |= (1u << sport::kMap) | (1u << sport::kAmbient); break;
            case kIntakeTemp: need |= 1u << sport::kIntakeTemp; break;
            case kChargeTemp: need |= 1u << sport::kChargeTemp; break;
            case kRail: need |= 1u << sport::kRail; break;
            case kSpeed: case kSpeedMph: need |= 1u << sport::kSpeed; break;
            case kTorque: need |= 1u << sport::kTorque; break;
            case kTurboCooldown: need |= (1u << sport::kRpm) | (1u << sport::kTorque); break;
            case kAirFlow: need |= 1u << sport::kAirFlow; break;
            case kPedal: need |= 1u << sport::kPedal; break;
            case kOilPressure: case kOilPressurePsi: need |= 1u << sport::kOilPressure; break;
            case kFuelTemp: need |= 1u << sport::kFuelTemp; break;
            default:
                if ((plan_.values[i].shown >= kTireP0 && plan_.values[i].shown <= kTireT3) ||
                    (plan_.values[i].shown >= kTireP0Psi && plan_.values[i].shown <= kTireP3Psi)) {
                    need |= (1u << sport::kTyre0) | (1u << sport::kTyre1) | (1u << sport::kTyre2) | (1u << sport::kTyre3);
                }
                break;
            }
        }
        unsigned mask = 0;
        for (unsigned m = 0; m < unsigned(sport::kCount); ++m) {
            if (!(need & (1u << m))) continue;
            const int slot = sport::ddeSlot(sport::Metric(m));
            if (slot < 0 || table_.has(slot)) mask |= 1u << m;
        }
        return mask;
    }

    // the record is longer than the DPF one: the page reads it whole
    static bool readLine(char (&line)[640]) {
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
            const int gauge = int(sport::tyreMillibar(value)) - atmosphere_mbar;
            if (gauge >= 0) tire_millibar(sport::tyrePosition(value), gauge, ms);
            tire_temperature(sport::tyrePosition(value), sport::tyreCelsius(value), ms);
            break;
        }
        case sport::kGearboxOil: gearbox(value, ms); break;
        case sport::kGear: gear(value, ms); break;
        case sport::kAsh: if (value >= 0 && value <= 99999) live_.ash10.set(value, ms); break;
        case sport::kRpm: rpm(value, ms); break;
        case sport::kMap: if (value >= 0 && value <= 9999) live_.map_mbar.set(value, ms); break;
        case sport::kAmbient: if (value >= 300 && value <= 2000) live_.amb_mbar.set(value, ms); break;
        case sport::kIntakeTemp: if (value >= -60 && value <= 250) live_.intake_temp.set(value, ms); break;
        case sport::kChargeTemp: if (value >= -60 && value <= 250) live_.charge_temp.set(value, ms); break;
        case sport::kRail: if (value >= 0 && value <= 5000) live_.rail.set(value, ms); break;
        case sport::kSpeed: speed(value, ms); break;
        case sport::kTorque: torque(value, ms); break;
        case sport::kAirFlow: if (value >= 0 && value <= 9999) live_.air_flow.set(value, ms); break;
        case sport::kPedal: if (value >= 0 && value <= 100) live_.pedal.set(value, ms); break;
        case sport::kOilPressure: oil_pressure_mbar(value, ms); break;
        case sport::kFuelTemp: if (value >= -60 && value <= 200) live_.fuel_temp.set(value, ms); break;
        default: break;
        }
    }

    void collect(uint64_t now_ms) {
        char line[640];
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
