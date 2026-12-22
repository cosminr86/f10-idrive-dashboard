// SPDX-License-Identifier: GPL-3.0-only
// when a quiet CDS value is asked for again, and the worker's permission record
#include "platform/sport-page/poll.hpp"
#include <assert.h>

using namespace sport_page;

static void quietValues() {
    Poll rpm;
    assert(rpm.due(1000, 0, 1000));
    assert(!rpm.due(1500, 0, 1000));
    rpm.answered();
    assert(!rpm.due(2100, 1900, 1000));
    assert(rpm.due(2900, 1900, 1000));
    assert(!rpm.due(3000, 1900, 1000));
    rpm.refresh();
    assert(!rpm.due(3000, 1900, 1000));
    assert(!rpm.expire(7899));
    assert(rpm.expire(7900));
    assert(!rpm.expire(7901));
    // the first value after a missed answer may be the old one, so it only opens the next request
    assert(!rpm.answered());
    assert(rpm.due(10100, 9050, 1000));
    assert(rpm.expire(20000));
    assert(rpm.due(20000, 9050, 1000));
    assert(!rpm.due(0, 0, 1000));
    assert(Poll::quiet(torque, true) == 1000 && Poll::quiet(coolant, true) == 2500);
    assert(Poll::quiet(speed, false) == 1000 && Poll::quiet(speed, true) == 300);
    Poll kmh;
    assert(kmh.due(1000, 0, Poll::quiet(speed, true)));
    kmh.blur();
    kmh.refresh();
    assert(!kmh.due(4000, 0, 300));
    assert(!kmh.answered() && kmh.due(4000, 0, 300));
    assert(kmh.answered() && kmh.answered());
    kmh.refresh();
    assert(!kmh.due(1250, 1000, Poll::quiet(speed, true)) && kmh.due(1300, 1000, Poll::quiet(speed, true)));
}

// a car that stays silent is asked ever more slowly, and at last only when the page opens again
static void silentCar() {
    Poll kmh;
    const unsigned asked_s[] = {1, 6, 11, 16, 26, 46, 86, 166, 246, 326, 406, 486};
    unsigned asks = 0;
    for (unsigned s = 1; s < 3000; ++s) {
        kmh.expire(s * 1000);
        if (!kmh.due(s * 1000, 0, 1000)) continue;
        assert(asks < 12 && asked_s[asks] == s);
        ++asks;
    }
    assert(asks == 12);
    kmh.refresh();
    assert(kmh.due(3000000, 0, 1000) && kmh.expire(3005000) && !kmh.due(3900000, 0, 1000));
    // it speaks again: normal requests from the next value on
    assert(!kmh.answered() && kmh.due(3900000, 0, 1000) && kmh.answered());
    assert(!kmh.due(3900900, 0, 1000) && kmh.due(3901000, 0, 1000));
}

static void partialRecovery() {
    Sample v[5] = {}, d[5] = {};
    Permission want = {1000, 9};
    v[rpm].stamp = 1030;
    v[rpm].value = 950;
    assert(want.narrow(v, 1040));
    char text[64];
    assert(want.format(text, sizeof text) == 11 && !strcmp(text, "1000 250 8\n"));
    mergeRecord("S2 930 1100 0 0 0 0 900 95\n", d, 1040, 100);
    assert(liveValues(v, d, 1040).oil == 95 && liveValues(v, d, 1040).rpm == 950);
    mergeRecord("S2 0 0 0 0 0 0 1045 96\n", d, 1050, 100);
    assert(liveValues(v, d, 1050).oil == 96);
    v[oil].stamp = 1055;
    v[oil].value = 97;
    assert(want.narrow(v, 1060) && !want.mask && liveValues(v, d, 1060).oil == 97);
}

int main() {
    Sample d[5] = {};
    mergeRecord("930 1100 0 0 0 0 900 95\n", d, 1040, 100);
    assert(!display(d, 1040).valid);
    assert(!refusedField("S2 refused 99 1\n", 1040, 100));
    assert(!refusedField("S2 refused 1041 1\n", 1040, 100));
    assert(!refusedField("S2 refused 900 3\n", 1040, 100));
    assert(!refusedField("S2 refused 900 8 extra\n", 1040, 100));
    quietValues();
    silentCar();
    partialRecovery();
    puts("Sport quiet CDS values and partial CDS recovery passed");
}
