// SPDX-License-Identifier: GPL-3.0-only
// reads the page plan (plan.cfg, made by panel/plan.py from the layout of the editor) when the page is loaded
#ifndef APPS_CAR_F10_PAGE_PLAN_FILE_HPP
#define APPS_CAR_F10_PAGE_PLAN_FILE_HPP
#include "apps/car-f10/page/plan_types.hpp"
#include <stdio.h>
#include <string.h>

namespace sport_page {
namespace plan_file {
// a group of size models from first on lies on the page
inline bool models(const PlanData& p, unsigned first, unsigned size) {
    return first >= plan_first && first < plan_first + plan_max_models && first + size <= plan_first + p.models;
}

// a picture number of the image archive (panel/plan.py numbers the pills and figures from 58000 on)
inline bool picture(int id) { return id > 0 && id <= 65535; }

enum { fields = 30 };

inline bool value(const char* text, const PlanData& p, PlanValue& out) {
    int f[fields], used = 0;
    for (int i = 0; i < fields; ++i, text += used)
        if (sscanf(text, "%d%n", &f[i], &used) != 1) return false;
    const int shown = f[0], cells = f[1], decimals = f[2], point = f[3], pill = f[4], pill_image = f[5], first = f[6];
    const int* sets = f + 7;
    const int* points = f + 7 + plan_max_sets;
    const int rules = f[7 + 2*plan_max_sets];
    const int* rule = f + 8 + 2*plan_max_sets;
    if (shown < 0 || shown >= kShownCount || cells < 1 || cells > 6 || decimals < 0 || decimals > 6) return false;
    if (point != -1 && (point < 1 || point >= cells)) return false;
    if (pill ? pill < 0 || !models(p, unsigned(pill), 1) || !picture(pill_image) : pill_image != 0) return false;
    if (first < 0 || !models(p, unsigned(first), unsigned(cells))) return false;
    if (rules < 0 || rules > plan_max_rules) return false;
    for (int i = 0; i < plan_max_sets; ++i) {
        if ((sets[i] && !picture(sets[i])) || (points[i] && !picture(points[i]))) return false;
        out.set[i] = unsigned(sets[i]);
        out.point_set[i] = unsigned(points[i]);
    }
    if (!sets[0] || (point >= 0 && !points[0])) return false;
    for (int i = 0; i < plan_max_rules; ++i) {
        const int at_most = rule[3*i], limit = rule[3*i + 1], set = rule[3*i + 2];
        if (i < rules && (set < 0 || set >= plan_max_sets || !sets[set] || (point >= 0 && !points[set]))) return false;
        out.rule[i].at_most = at_most != 0;
        out.rule[i].limit = limit;
        out.rule[i].set = static_cast<unsigned char>(i < rules ? set : 0);
    }
    out.shown = static_cast<unsigned char>(shown);
    out.cells = static_cast<unsigned char>(cells);
    out.decimals = static_cast<unsigned char>(decimals);
    out.point = point;
    out.pill = unsigned(pill);
    out.pill_image = unsigned(pill_image);
    out.first_cell = unsigned(first);
    out.rules = static_cast<unsigned char>(rules);
    return true;
}

inline bool read(FILE* file, PlanData& p) {
    static const char* const names[] = {"models", "ring", "arms", "lights_front", "lights_rear", "dpf_pill", "dpf_dot",
                                        "soot", "doors"};
    unsigned* const numbers[] = {&p.models, &p.ring, &p.arms, &p.lights_front, &p.lights_rear, &p.dpf_pill, &p.dpf_dot,
                                 &p.soot, &p.doors};
    char line[512];
    if (!fgets(line, sizeof line, file) || strncmp(line, "F10PLAN 1", 9)) return false;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i) {
        const size_t length = strlen(names[i]);
        int number = 0;
        if (!fgets(line, sizeof line, file) || strncmp(line, names[i], length) || line[length] != ' ' ||
            sscanf(line + length, "%d", &number) != 1 || number < 0 || number >= 1000) return false;
        *numbers[i] = unsigned(number);
    }
    if (p.models > plan_max_models) return false;
    if (p.ring && (!models(p, p.ring, 1) || !models(p, p.arms, 4))) return false;
    if (p.lights_front && (!models(p, p.lights_front, 1) || !models(p, p.lights_rear, 1))) return false;
    if (p.dpf_pill && (!models(p, p.dpf_pill, 1) || !models(p, p.dpf_dot, 1) || !models(p, p.soot, 3))) return false;
    if (p.doors && !models(p, p.doors, 4)) return false;
    while (fgets(line, sizeof line, file)) {
        if (!strncmp(line, "value ", 6)) {
            if (p.count >= plan_max_values || !value(line + 6, p, p.values[p.count])) return false;
            ++p.count;
            continue;
        }
        // the last line says how many values there were: a file that was cut short is not used
        int count = -1;
        return !strncmp(line, "end ", 4) && sscanf(line + 4, "%d", &count) == 1 && count == int(p.count);
    }
    return false;
}
}

// false, and an empty plan (the page keeps the pictures of its description), when the file is missing or does not add up
inline bool load_plan(const char* path, PlanData& plan) {
    memset(&plan, 0, sizeof plan);
    FILE* file = fopen(path, "r");
    if (!file) return false;
    const bool ok = plan_file::read(file, plan);
    fclose(file);
    if (!ok) memset(&plan, 0, sizeof plan);
    return ok;
}
}
#endif
