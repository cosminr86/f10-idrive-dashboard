// SPDX-License-Identifier: GPL-3.0-only
// feed routing, visit boundaries and evidence from the fake HMI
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

TEST_SPORT_FILES("feeds.so", "FEEDS");
using namespace sport_page;
using page_runtime::simulated_ms;
using bmw::properties;

struct Panel : Screen {
    unsigned visits, calls, index;
    uint64_t stamp;
    char text[160];
    unsigned readings() const { return 0; }
    unsigned first() const { return 32; }
    unsigned count() const { return 1; }
    void enter() { ++visits; stamp = 0; }
    void select(const SportData& d, unsigned* ids) {
        assert(!d.valid);
        ids[0] = stamp ? 2 : 1;
    }
    void blank(unsigned* ids) { ids[0] = 1; }
    const Feed* feed(unsigned i) const {
        static const Feed specs[] = {{"sensors.fuel", 700, 900, true}, {"driving.odometer", 400, 600, false},
                                     {"driving.acceleration", 200, 300, true}};
        return i < 3 ? specs + i : 0;
    }
    void deliver(unsigned i, const char* value, uint64_t ms) {
        ++calls;
        index = i;
        stamp = ms;
        strcpy(text, value ? value : "invalid");
    }
};

static void send(unsigned i, const char* text) {
    unsigned short payload[180] = {};
    for (unsigned j = 0; text[j]; ++j) payload[j] = (unsigned char)text[j];
    bmw::CdsDelegate handler = properties[i].handler;
    assert(handler.function(handler.object, bmw::BasicString<unsigned short>(payload)));
}

static unsigned logged(const char* part) {
    FILE* log = fopen(files.page_log, "r");
    assert(log);
    char line[200];
    unsigned count = 0;
    while (fgets(line, sizeof line, log)) if (strstr(line, part)) ++count;
    fclose(log);
    return count;
}

static void deliveries(Panel& panel) {
    assert(bmw::subscriptions == 3 && !strcmp(properties[0].name, "sensors.fuel"));
    assert(!strcmp(properties[1].name, "driving.odometer") && !strcmp(properties[2].name, "driving.acceleration"));
    assert(properties[0].interval_ms == 700 && properties[1].interval_ms == 400 && properties[2].interval_ms == 200);
    send(1, "{\"odometer\":23}");
    assert(panel.index == 1 && panel.stamp == simulated_ms && !strcmp(panel.text, "{\"odometer\":23}"));
    assert(!logged("odometer\":23"));
    send(0, "x\x80");
    assert(!panel.index && !strcmp(panel.text, "invalid"));
    char data[161];
    memset(data, 'a', 160);
    data[160] = 0;
    send(0, data);
    assert(!strcmp(panel.text, "invalid"));
    data[159] = 0;
    send(0, data);
    assert(strlen(panel.text) == 159);
    data[120] = '\n';
    data[121] = 0;
    assert(logged(data) == 1 && logged("CDS sensors.fuel aaa") == 1);
    send(0, "again");
    assert(!logged("again"));
    simulated_ms += 899;
    bmw::dispatch();
    assert(properties[0].gets == 1 && properties[1].gets == 2 && bmw::models[32] == 2);
    ++simulated_ms;
    bmw::dispatch();
    assert(properties[0].gets == 2);
}

static void timeout(Panel& panel) {
    simulated_ms += 5000;
    bmw::dispatch();
    assert(logged("timed out for sensors.fuel") == 1 && properties[0].gets == 3);
    // only the time between two ticks is long here, so the log blames the page and not the car
    assert(logged("page loop stood still for 5000 ms") == 1);
    const unsigned calls = panel.calls;
    send(0, "late");
    assert(panel.calls == calls && logged("CDS sensors.fuel back after 5900 ms") == 1);
    send(0, "fresh");
    assert(panel.calls == calls + 1);
}

int main() {
    char dir[] = "feeds-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    library("feeds");
    bmw::expected = 3;
    bmw::IDispatcher dispatcher;
    bmw::Bundle bundle;
    Panel panel = Panel();
    Page page(dispatcher, "test", bundle, bundle, panel);
    simulated_ms = 4100;
    bmw::setFocus(true);
    bmw::dispatch();
    deliveries(panel);
    timeout(panel);
    const unsigned calls = panel.calls;
    simulated_ms = 14099;
    bmw::setFocus(false);
    send(0, "hidden");
    assert(!logged(" silent") && panel.calls == calls);
    bmw::setFocus(true);
    send(0, "early");
    bmw::dispatch();
    assert(panel.visits == 2 && !panel.stamp && panel.calls == calls && bmw::models[32] == 1);
    send(1, "stale");
    assert(panel.calls == calls);
    send(0, "another");
    assert(panel.calls == calls + 1 && !logged("another"));
    simulated_ms += 10000;
    bmw::setFocus(false);
    assert(logged("CDS driving.acceleration silent") == 1 && !logged("CDS sensors.fuel silent"));
    bmw::setFocus(true);
    bmw::dispatch();
    simulated_ms += 10000;
    page.close();
    send(0, "closed");
    assert(panel.calls == calls + 1 && logged("CDS driving.acceleration silent") == 1);
    assert(logged("CDS sensors.fuel silent") == 1 && bmw::subscriptions == 3);
    puts("Sport screen feeds passed");
}
