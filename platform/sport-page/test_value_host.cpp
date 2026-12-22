// SPDX-License-Identifier: GPL-3.0-only
// CDS member selection, rounding and the signed thousandths boundaries
#include "platform/sport-page/value.hpp"
#include <assert.h>

using sport_page::cds::thousandths;

static void scalar(const char* number, int64_t expected) {
    char text[96];
    snprintf(text, sizeof text, " { \"odometer\" : %s } \r\n", number);
    int64_t value = 42;
    assert(thousandths(text, "odometer", 0, value) && value == expected);
}

static void rejected() {
    const char* bad[] = {"null", "\"1\"", "1e2", "1E-3", "-", "+", ".1", "01", "1.", "1.0000000", "7 1",
                         "9223372036854775.8075", "-9223372036854775.8085", "9999999999999999999999999999",
                         "7,\"x\":8", "7,", "{}", "[]", "true", "- 4", "1.2.3", "7}junk"};
    int64_t value = 123;
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char text[96];
        snprintf(text, sizeof text, "{\"x\":%s}", bad[i]);
        assert(!thousandths(text, "x", 0, value) && value == 123);
    }
    assert(!thousandths(0, "x", 0, value));
    assert(!thousandths("{\"x\":1}", 0, 0, value));
    assert(!thousandths("{\"x\":1}", "x", "y", value));
    assert(!thousandths("{\"x\":{\"y\":1,\"b\":}}", "x", "y", value));
    assert(!thousandths("{\"x\":{\"y\":1,\"y\":2}}", "x", "y", value));
    assert(!thousandths("{\"z\":{\"x\":1}}", "x", 0, value));
    assert(!thousandths("{\"x\":{\"z\":{\"y\":2}}}", "x", "y", value));
}

int main() {
    scalar("+4294967295", 4294967295000LL);
    scalar("-0.000500", -1);
    scalar("0.000499", 0);
    scalar("-1.9995", -2000);
    scalar("1.2345", 1235);
    scalar("-3.1", -3100);
    scalar("9223372036854775.807499", 9223372036854775807LL);
    scalar("-9223372036854775.808", -9223372036854775807LL - 1);
    rejected();
    int64_t v;
    const char* fuel = "{\"range\":8,\"fuel\":{\"tanklevel\":22, \"range\":401,\"reserve\":0}}";
    assert(thousandths(fuel, "fuel", "range", v) && v == 401000);
    assert(thousandths(fuel, "fuel", "reserve", v) && v == 0);
    const char* mixed = "{\"a\":{\"extra\":[null,true,{\"b\":\"x\\\"y\"}],\"b\":-0.25,\"c\":false}}";
    assert(thousandths(mixed, "a", "b", v) && v == -250);
    puts("Sport CDS thousandths passed");
}
