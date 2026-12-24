// SPDX-License-Identifier: GPL-3.0-only
// the identifier table shared by the DPF page and its reader
#ifndef APPS_DPF_F10_DIDS_HPP
#define APPS_DPF_F10_DIDS_HPP
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace dpf_dids {
enum { core_slots = 4, slots = 17, max_gear_maps = 16 };
enum GearSymbol { gear_park = 100, gear_reverse = 101, gear_neutral = 102, gear_drive = 103 };

struct Row {
    unsigned did, first, bytes;
    bool is_signed;
    int mul, div, add;
};

struct GearMap {
    int raw, shown;
};

struct Table {
    Row rows[slots];
    GearMap gear_maps[max_gear_maps];
    unsigned gear_map_count;

    Table() : gear_map_count(0) {
        memset(rows, 0, sizeof rows);
        memset(gear_maps, 0, sizeof gear_maps);
    }

    bool has(int slot) const { return slot >= 0 && slot < slots && rows[slot].did != 0; }

    unsigned mask() const {
        unsigned bits = 0;
        for (int i = 0; i < core_slots; ++i) if (rows[i].did) bits |= 1u << i;
        return bits;
    }

    // what the page shows for the number the gearbox sends: a gear_map line decides, otherwise 0..99 is taken as it is.
    // -1 for the rest: an unknown code must never look like one of the letters, which are numbered from 100
    int mapGear(int raw) const {
        for (unsigned i = 0; i < gear_map_count; ++i)
            if (gear_maps[i].raw == raw) return gear_maps[i].shown;
        return raw >= 0 && raw < gear_park ? raw : -1;
    }

    bool line(const char* text) {
        static const char* const names[slots] = {
            "soot_g", "km_since_regen", "exhaust_c", "diff_mbar",
            "ash_g10", "rpm", "map_mbar", "amb_mbar", "intake_c", "charge_c",
            "rail_bar", "speed_kmh", "torque_nm", "air_kgh", "pedal_pct", "oil_mbar", "fuel_c"
        };
        if (text[0] == '#' || text[0] == '\n' || text[0] == '\r' || !text[0]) return true;
        if (!strncmp(text, "gear_map ", 9)) {
            int raw = -1;
            char token[8] = {};
            if (sscanf(text + 9, "%i %7s", &raw, token) != 2 || raw < 0 || raw > 255 || token[1] != 0) return false;
            int shown = -1;
            if (token[0] == 'P' || token[0] == 'p') shown = gear_park;
            else if (token[0] == 'R' || token[0] == 'r') shown = gear_reverse;
            else if (token[0] == 'N' || token[0] == 'n') shown = gear_neutral;
            else if (token[0] == 'D' || token[0] == 'd') shown = gear_drive;
            else if (token[0] >= '0' && token[0] <= '9') shown = token[0] - '0';
            if (shown < 0 || gear_map_count >= max_gear_maps) return false;
            gear_maps[gear_map_count].raw = int(raw);
            gear_maps[gear_map_count].shown = shown;
            ++gear_map_count;
            return true;
        }
        char name[24], sign;
        Row row;
        if (sscanf(text, "%23s %4x %u %u %c %d %d %d", name, &row.did, &row.first, &row.bytes, &sign,
                   &row.mul, &row.div, &row.add) != 8) return false;
        if (row.bytes < 1 || row.bytes > 4 || row.first > 64 || row.div < 1) return false;
        if (sign != 'u' && sign != 's') return false;
        row.is_signed = sign == 's';
        for (int i = 0; i < slots; ++i) {
            if (strcmp(name, names[i])) continue;
            rows[i] = row;
            return true;
        }
        return false;
    }

    bool load(const char* path) {
        *this = Table();
        FILE* file = fopen(path, "r");
        if (!file) return false;
        char text[160];
        bool ok = true;
        while (ok && fgets(text, sizeof text, file)) ok = line(text);
        fclose(file);
        if (!ok) *this = Table();
        return ok;
    }

    // data holds the bytes after 62 and the two identifier bytes
    bool decode(int slot, const uint8_t* data, unsigned size, unsigned& raw, int& value) const {
        return decodeAt(slot, data, size, rows[slot].first, raw, value);
    }

    // data holds only the field itself, as returned by a dynamic identifier built from this row
    bool decodeField(int slot, const uint8_t* data, unsigned size, unsigned& raw, int& value) const {
        return decodeAt(slot, data, size, 0, raw, value);
    }

    bool decodeAt(int slot, const uint8_t* data, unsigned size, unsigned first, unsigned& raw, int& value) const {
        const Row& row = rows[slot];
        if (!row.did || first + row.bytes > size) return false;
        raw = 0;
        for (unsigned i = 0; i < row.bytes; ++i) raw = (raw << 8) | data[first + i];
        int64_t n = raw;
        const int64_t span = int64_t(1) << (8 * row.bytes);
        if (row.is_signed && n >= span / 2) n -= span;
        n = n * row.mul / row.div + row.add;
        if (n < -99999 || n > 999999) return false;
        value = int(n);
        return true;
    }
};
}

#ifndef DPF_F10_DIDS_PATH
#define DPF_F10_DIDS_PATH "/var/opt/hmi/data/rw/Plugins/DpfF10/dpf-dids.cfg"
#endif
#endif
