// SPDX-License-Identifier: GPL-3.0-only
// the identifier table shared by the DPF page and its reader
#ifndef APPS_DPF_F10_DIDS_HPP
#define APPS_DPF_F10_DIDS_HPP
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace dpf_dids {
enum { slots = 4 };

struct Row {
    unsigned did, first, bytes;
    bool is_signed;
    int mul, div, add;
};

struct Table {
    Row rows[slots];

    Table() { memset(rows, 0, sizeof rows); }

    unsigned mask() const {
        unsigned bits = 0;
        for (int i = 0; i < slots; ++i) if (rows[i].did) bits |= 1u << i;
        return bits;
    }

    bool line(const char* text) {
        static const char* const names[] = {"soot_g", "km_since_regen", "exhaust_c", "diff_mbar"};
        if (text[0] == '#' || text[0] == '\n' || text[0] == '\r' || !text[0]) return true;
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
