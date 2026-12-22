// SPDX-License-Identifier: GPL-3.0-only
// deterministic tests of the metric reader without DSI
#include "platform/sport-reader/session.hpp"
#include "platform/sport-reader/route.hpp"
#include <assert.h>

namespace {
using namespace sport;

const uint8_t rpm[] = {0xF0, 0x63, 0x71, 1, 0x0F, 0x0B, 0x12, 0, 5, 0x62, 0x48, 7, 0x2E, 0xE2};
const uint8_t speed[] = {0xF0, 0x63, 0x71, 1, 0x0F, 0x0B, 0x12, 0, 5, 0x62, 0x4A, 0xB1, 0x2D, 0x40};
const uint8_t coolant[] = {0xF0, 0x63, 0x71, 1, 0x0F, 0x0B, 0x12, 0, 4, 0x62, 0x43, 0, 190};
const uint8_t oil[] = {0xF0, 0x63, 0x71, 1, 0x0F, 0x0B, 0x12, 0, 5, 0x62, 0x44, 2, 0, 200};
const uint8_t pending[] = {0xF0, 0x63, 0x7F, 0x31, 0x78};
const uint8_t negative[] = {0xF0, 0x63, 0x71, 1, 0x0F, 0x0B, 0x12, 0, 3, 0x7F, 0x22, 0x31};

void testMessages() {
    const unsigned ids[] = {0x4807, 0x4AB1, 0x4300, 0x4402};
    for (unsigned i = 0; i < kCount; ++i) {
        const std::vector<uint8_t> bytes = request(Metric(i));
        const uint8_t prefix[] = {0x63, 0xF0, 0x31, 1, 0x0F, 0x0B, 0x12, 0, 3, 0x22};
        assert(bytes.size() == 12 && !memcmp(&bytes[0], prefix, 10) && be16(&bytes[10]) == ids[i]);
    }
    assert(request(kCount).empty());
    Reading value;
    for (size_t i = 0; i < sizeof rpm; ++i) assert(decode(kRpm, rpm, i, value) == kBad);
    assert(decode(kCoolant, oil, sizeof oil, value) == kBad);
    assert(decode(kRpm, speed, sizeof speed, value) == kBad);
    assert(decode(kRpm, negative, sizeof negative, value) == kRefused);
    assert(decode(kRpm, pending, sizeof pending, value) == kPending);
    assert(scaled(kCoolant, 0) == -48 && scaled(kCoolant, 62) == -2 && scaled(kCoolant, 64) == 0);
    uint8_t bad[sizeof oil];
    for (unsigned i = 0; i < 12; ++i) {
        memcpy(bad, oil, sizeof oil);
        bad[i] ^= 0x80;
        assert(decode(kOil, bad, sizeof bad, value) == kBad);
    }
}

void testDemand() {
    const char* line = "1000 250 15\n";
    const Demand d = parseWant(line, strlen(line));
    assert(d.at(1000) == 15 && d.at(1499) == 15 && d.at(1500) == kIdle && d.at(999) == kInvalid);
    const char* bad[] = {"1000 150 1\n", "1000 250\n", "1000 250 1\n ", "1000 250 01\n",
                         "1000 250 0\n", "1000 250 16\n", "1000 250 +2\n", "1000 250 4\r\n",
                         "0 250 1\n", "1000 250 1", "18446744073709551616 250 1\n"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i)
        assert(parseWant(bad[i], strlen(bad[i])).mask == kInvalid);
    assert(parseWant(NULL, 0).mask == kInvalid && Demand().at(1000) == kIdle);
    for (unsigned i = 1; i <= 15; ++i) {
        char text[32];
        const int length = snprintf(text, sizeof text, "1 250 %u\n", i);
        assert(parseWant(text, length).at(5) == i);
    }
}

void testRoute() {
    unsigned target = 0;
    const uint8_t record[] = {1, 0, 0, 0, 4, 0x10, 0xF0, 6};
    const uint8_t two[] = {2, 0, 0, 0, 4, 0x10, 0xF0, 6, 5, 0x10, 0xF0, 6};
    const uint8_t other[] = {1, 0, 0, 0, 5, 0x10, 0xF0, 6};
    assert(!registryTarget(two, sizeof two, target) && !target);
    assert(!registryTarget(record, 7, target) && !target);
    assert(registryTarget(record, sizeof record, target) && target == 0x1004);
    assert(!registryTarget(other, sizeof other, target));
    nbt::most::View m = {0, 2, 0, 0x2063, 0x1004, 6, 0xF0, 0x050, 0xC, 4, rpm, sizeof rpm, 0};
    const uint8_t zero[] = {2, 0, 0, 0, 0, 0, 0xF0, 6, 4, 0x10, 0xF0, 6};
    assert(registryTarget(zero, sizeof zero, target) && target == 0x1004);
    assert(matches(m, target, 0x2063) && !matches(m, target, 0x2064) && !matches(m, 0x1005, 0x2063));
    m.op = 0;
    assert(!matches(m, target, 0x2063));
}

void testRound() {
    Session s;
    Samples out;
    char line[128];
    const uint8_t* samples[] = {rpm, speed, coolant, oil};
    const size_t sizes[] = {sizeof rpm, sizeof speed, sizeof coolant, sizeof oil};
    assert(out.format(line, sizeof line) > 0 && !strcmp(line, "S2 0 0 0 0 0 0 0 0\n"));
    for (int i = 0; i < kCount; ++i) {
        const int time = 1000 * (i + 1);
        assert(s.metric() == Metric(i) && s.queue(kAll, time) && s.begin(kAll, time));
        assert(!s.queue(kAll, time) && !s.begin(kAll, time));
        s.receive(samples[i], sizes[i], time + 30);
        assert(!s.take(out, time + 40));
        s.sent(true, time + 45);
        assert(s.take(out, time + 50));
        assert(!s.queue(kAll, time + 299));
    }
    assert(s.metric() == kRpm && s.queue(kAll, 4301));
    assert(out.format(line, sizeof line) > 0 && !strcmp(line, "S2 1030 3001 2030 91 3030 95 4030 102\n"));
}

void testStops() {
    Session s;
    Samples out;
    assert(s.queue(kAll, 1000) && s.begin(kAll, 1000));
    Session bad(s), timeout(s), blocked(s), duplicate(s), pending_read(s), failed(s);
    bad.receive(negative, sizeof negative, 1100);
    assert(bad.status() == kExchange && !bad.queue(kAll, 7000));
    assert(bad.event().refused.mask == 1 && bad.event().refused.started_ms == 1000);
    timeout.sent(true, 1010);
    assert(timeout.check(2999) && !timeout.check(3000) && !timeout.queue(kAll, 4000));
    assert(!timeout.event().refused.mask);
    blocked.receive(rpm, sizeof rpm, 1100);
    assert(!blocked.take(out, 3000) && blocked.status() == kExchange);
    duplicate.receive(rpm, sizeof rpm, 1100);
    duplicate.receive(negative, sizeof negative, 1101);
    assert(!duplicate.event().refused.mask);
    assert(!duplicate.check(1102));
    pending_read.sent(true, 1099);
    pending_read.receive(pending, sizeof pending, 1100);
    pending_read.receive(pending, sizeof pending, 5900);
    assert(pending_read.check(5999) && !pending_read.check(6000));
    assert(!pending_read.event().refused.mask);
    failed.sent(false, 1050);
    failed.receive(negative, sizeof negative, 1060);
    assert(!failed.event().refused.mask);
    assert(failed.status() == kLink && !failed.queue(kAll, 5000));
    s.restrictTo(kIdle);
    s.sent(true, 1020);
    s.receive(rpm, sizeof rpm, 1111);
    assert(!s.take(out, 1150) && !out.time_ms[kRpm] && s.status() == kOk);
    assert(s.queue(kAll, 1500));
    s.restrictTo(kIdle);
    assert(!s.begin(kAll, 1500));
    assert(s.queue(kAll, 1510) && !s.check(3510));
}
}

int main() {
    testMessages();
    testDemand();
    testRoute();
    testRound();
    testStops();
    puts("Sport reader offline checks passed");
}
