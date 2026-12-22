// SPDX-License-Identifier: GPL-3.0-only
// The identifiers of extra-ids.cfg: compiled from the file in the repository (run_tests.py passes CAR_EXTRA_IDS), tried
// in order when the built-in one is not known, kept once one answers. Replies are simulated.
#define DPF_F10_DIDS_PATH "no-such-file.cfg"
#include "apps/car-f10/reader/session.hpp"
using namespace sport;
static int fails = 0, total = 0;
#define CHECK(x) do { ++total; if (!(x)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static std::vector<uint8_t> reply(unsigned address, const std::vector<uint8_t>& uds) {
    const uint8_t head[] = {0xF0, 0x63, 0x71, 0x01, 0x0F, 0x0B, uint8_t(address), 0, uint8_t(uds.size())};
    std::vector<uint8_t> p(head, head + sizeof head);
    p.insert(p.end(), uds.begin(), uds.end());
    return p;
}
static std::vector<uint8_t> refusal(unsigned address, int nrc) {
    const uint8_t uds[] = {0x7F, 0x22, uint8_t(nrc)};
    return reply(address, std::vector<uint8_t>(uds, uds + sizeof uds));
}
static std::vector<uint8_t> tyre(unsigned address, unsigned did) {
    const uint8_t uds[] = {0x62, uint8_t(did >> 8), uint8_t(did), 1, 2, 3, 4, 0x01, 0x0D, 0x93, 0x07, 0x0D, 0x16, 0, 0};
    return reply(address, std::vector<uint8_t>(uds, uds + sizeof uds));
}
// ask for the metric as soon as it has rested and feed the reply
static bool answer(Session& s, Metric m, long long& now, const std::vector<uint8_t>& p) {
    now += 400000;
    if (!s.queue(bit(m), now) || !s.begin(bit(m), now)) return false;
    s.sent(true, now);
    s.receive(&p[0], p.size(), now + 10);
    Samples out;
    return s.take(out, now + 20);
}

int main() {
    // the built-in identifiers first
    CHECK(unit(kTyre0) == 0x20 && did(kTyre0) == 0xDCD5 && unit(kGear) == 0x18 && did(kGear) == 0xDA2E);

    Session s;
    long long now = 10000;
    // a refusal that does not mean "unknown identifier" changes nothing
    answer(s, kTyre0, now, refusal(0x20, 0x22));
    CHECK(did(kTyre0) == 0xDCD5);
    answer(s, kTyre0, now, refusal(0x20, 0x31));
    CHECK(unit(kTyre0) == 0x20 && did(kTyre0) == 0xDCC1 && did(kTyre1) == 0xDCD6);   // each block on its own
    const std::vector<uint8_t> asked = request(kTyre0, 0);
    CHECK(asked.size() == 12 && asked[6] == 0x20 && asked[10] == 0xDC && asked[11] == 0xC1);
    // the head unit's own refusal moves on too
    const uint8_t hu[] = {0xF0, 0x63, 0x7F, 0x31, 0x22};
    answer(s, kTyre0, now, std::vector<uint8_t>(hu, hu + sizeof hu));
    CHECK(unit(kTyre0) == 0x29 && did(kTyre0) == 0xDC98);
    // after the last one the built-in one again
    answer(s, kTyre0, now, refusal(0x29, 0x31));
    CHECK(unit(kTyre0) == 0x20 && did(kTyre0) == 0xDCD5);
    answer(s, kTyre0, now, refusal(0x20, 0x31));
    // one that answers is decoded and kept, even if it is refused later
    CHECK(answer(s, kTyre0, now, tyre(0x20, 0xDCC1)));
    answer(s, kTyre0, now, refusal(0x20, 0x31));
    CHECK(did(kTyre0) == 0xDCC1 && s.status() == kOk);

    // a value with no extra identifier stays as it is
    answer(s, kGear, now, refusal(0x18, 0x31));
    CHECK(did(kGear) == 0xDA2E);

    printf("%d checks, %d failures\n", total, fails);
    return fails ? 1 : 0;
}
