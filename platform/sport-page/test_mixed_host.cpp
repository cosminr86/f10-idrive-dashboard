// SPDX-License-Identifier: GPL-3.0-only
// a shared temperature subscription alongside the full set of screen feeds and an app program per visit
#define SPORT_DME_FALLBACK 1
#include "platform/sport-page/test_hmi_host.hpp"
namespace page_runtime {
static uint64_t simulated_ms = 1000;
static uint64_t testTime() { return simulated_ms; }
}
#define now_ms testTime
#include "platform/sport-page/page.cpp"
#include "platform/sport-page/visit.cpp"
#include "platform/sport-page/subscriptions.cpp"
#include "platform/sport-page/tick.cpp"
#undef now_ms

TEST_SPORT_FILES("mixed.so", "MIXED");
using namespace sport_page;
using bmw::properties;

struct Mixed : Screen {
    unsigned received;
    unsigned first() const { return 32; }
    unsigned count() const { return 1; }
    unsigned readings() const { return SPORT_COOLANT | SPORT_OIL; }
    const char* program() const { return "./extra"; }
    const Feed* feed(unsigned i) const {
        static const Feed specs[] = {
            {"a", 100, 500, true}, {"b", 100, 500, true}, {"c", 100, 500, true}, {"d", 100, 500, true},
            {"e", 100, 500, true}, {"f", 100, 500, true}, {"g", 100, 500, true}, {"h", 100, 500, true}
        };
        assert(i < max_feeds);
        return specs + i;
    }
    void deliver(unsigned i, const char*, uint64_t) { received |= 1u << i; }
    void select(const SportData& d, unsigned* ids) {
        if (d.valid) assert(d.valid == readings() && d.coolant == 95 && d.oil == 105);
        ids[0] = d.valid ? 2 : 1;
    }
    void blank(unsigned* ids) { ids[0] = 1; }
};

static void send(unsigned i) {
    const char* text = i ? "{}" : "{\"temperature\":{\"oil\":105,\"engine\":95}}";
    unsigned short payload[64] = {};
    for (unsigned j = 0; text[j]; ++j) payload[j] = text[j];
    bmw::CdsDelegate handler = properties[i].handler;
    assert(handler.function(handler.object, bmw::BasicString<unsigned short>(payload)));
}

int main() {
    char dir[] = "mixed-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    library("mixed");
    bmw::expected = 9;
    bmw::IDispatcher dispatcher;
    bmw::Bundle bundle;
    Mixed screen = Mixed();
    Page page(dispatcher, "test", bundle, bundle, screen);
    page_runtime::simulated_ms += 3100;
    bmw::setFocus(true);
    bmw::dispatch();
    assert(bmw::subscriptions == 9 && !strcmp(properties[0].name, "engine.temperature"));
    assert(properties[0].interval_ms == 1000 && properties[0].gets == 1);
    for (unsigned i = 0; i < 9; ++i) send(i);
    assert(screen.received == 255);
    page_runtime::simulated_ms += 2300;
    bmw::dispatch();
    assert(!readers && programs == 1 && properties[0].gets == 1 && bmw::models[32] == 2);
    page_runtime::simulated_ms += 200;
    bmw::dispatch();
    assert(properties[0].gets == 2);
    screen.received = 0;
    bmw::rejected = 1;
    page_runtime::simulated_ms += 2500;
    bmw::dispatch();
    send(8);
    assert(!screen.received && bmw::models[32] == 1);
    assert(programs == 1);
    bmw::setFocus(false);
    page_runtime::simulated_ms += 1000;
    if (bmw::queue.load()) bmw::dispatch();
    bmw::setFocus(true);
    bmw::dispatch();
    assert(programs == 2);
    page.close();
    puts("Sport temperatures and eight feeds passed");
}
