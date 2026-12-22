// host test of the generated page plan (plan.cfg, made from panel/layout.json): the page reads it, every model is used
// once, the pictures and the rules make sense, and the page fits what iDrive draws
// usage: test_car_plan <plan.cfg>
#define PLATFORM_SPORT_PAGE_LAUNCH_HPP
namespace sport_page { static inline int launch(const char*) { return 0; } static inline bool alive(int) { return false; } }
#include "apps/car-f10/page/car.hpp"
#include <stdio.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

using namespace sport_page;

int main(int argc, char** argv) {
    static PlanData plan;
    CHECK(argc > 1 && load_plan(argv[1], plan) && plan.models && plan.count);
    unsigned used[max_images] = {};
    unsigned total = 0;
    const unsigned first = plan_first, models = plan.models;
    CHECK(models + 2 <= max_images);   // plus the two backdrops: the images iDrive draws on a page
    auto use = [&](unsigned model, unsigned count) {
        CHECK(model >= first && model + count <= first + models);
        for (unsigned i = 0; i < count && model >= first && model + i < first + models; ++i) ++used[model + i - first];
        total += count;
    };
    if (plan.ring) { use(plan.ring, 5); CHECK(plan.arms == plan.ring + 1); }
    use(plan.lights_front, 2);
    CHECK(plan.lights_rear == plan.lights_front + 1);
    if (plan.dpf_pill) { use(plan.dpf_pill, 1); use(plan.dpf_dot, 1); use(plan.soot, 3); }
    use(plan.doors, 4);
    for (unsigned i = 0; i < unsigned(plan.count); ++i) {
        const PlanValue& v = plan.values[i];
        CHECK(v.shown < kShownCount && v.cells >= 1 && v.cells <= 6);
        CHECK(v.decimals < v.cells || v.decimals == 0);
        CHECK(v.point == (v.decimals ? int(v.cells) - int(v.decimals) : -1));
        CHECK(!!v.pill == !!v.pill_image);
        if (v.pill) { use(v.pill, 1); CHECK(v.first_cell == v.pill + 1); }
        use(v.first_cell, v.cells);
        unsigned sets = 0;
        while (sets < plan_max_sets && v.set[sets]) ++sets;
        CHECK(sets >= 1 && v.set[0] >= 58000);
        for (unsigned k = 0; k < sets; ++k) CHECK(!!v.point_set[k] == (v.point >= 0));
        CHECK(v.rules <= plan_max_rules);
        for (unsigned r = 0; r < v.rules; ++r) CHECK(v.rule[r].set < sets);
    }
    for (unsigned i = 0; i < models; ++i) CHECK(used[i] == 1);   // no model twice, none forgotten
    CHECK(total == models);
    printf("%d checks, %d failures; the page has %u models + 2 backdrops of the 60 iDrive draws\n", checks, failures, models);
    return failures != 0;
}

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(".", "libCarF10.so", "w", "d", "l", "p", "r", "CAR");
