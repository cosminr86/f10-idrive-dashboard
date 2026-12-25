// The car page's reader: requests and decoding for the DDE (as for the DPF), RDC (tyres) and gearbox, on simulated replies.
// The RDC and gearbox replies are the ones read with Tool32 on the car (address 0x20: 22 DC D5..D8; address 0x18: 22 DA 12, 22 DA 2E).
#define DPF_F10_DIDS_PATH "test-car-dids.cfg"
#include "apps/car-f10/reader/session.hpp"
#include "apps/car-f10/reader/stats.hpp"
#include <string>
using namespace sport;
static int fails = 0, total = 0;
#define CHECK(x) do { ++total; if (!(x)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static std::vector<uint8_t> bytes(std::initializer_list<int> v) {
    std::vector<uint8_t> out;
    for (int x : v) out.push_back(uint8_t(x));
    return out;
}
// raspunsul tunelului: F0 63 71 01 0F 0B <adresa> <lungime> <UDS>
static std::vector<uint8_t> reply(unsigned address, const std::vector<uint8_t>& uds) {
    uint8_t head[] = {0xF0, 0x63, 0x71, 0x01, 0x0F, 0x0B, uint8_t(address), uint8_t(uds.size() >> 8), uint8_t(uds.size())};
    std::vector<uint8_t> p(head, head + sizeof head);
    p.insert(p.end(), uds.begin(), uds.end());
    return p;
}
static Result decodeReply(Metric m, unsigned step, const std::vector<uint8_t>& uds, Reading& out) {
    const std::vector<uint8_t> p = reply(unit(m), uds);
    return decode(m, step, &p[0], p.size(), out);
}
static std::vector<uint8_t> uds(std::initializer_list<int> head, std::initializer_list<int> tail) {
    std::vector<uint8_t> out = bytes(head), more = bytes(tail);
    out.insert(out.end(), more.begin(), more.end());
    return out;
}

// the control unit's reply for the given metric and step (values as on the car)
static std::vector<uint8_t> answerFor(Metric m, unsigned step) {
    if (m == kGear) return reply(0x18, bytes({0x62, 0xDA, 0x2E, 0x00, 0x04}));
    if (m == kGearboxOil) return reply(0x18, bytes({0x62, 0xDA, 0x12, 0x00, 0x60}));
    if (m >= kTyre0 && m <= kTyre3)
        return reply(0x20, uds({0x62, 0xDC, 0xD5 + int(m - kTyre0)}, {1, 2, 3, 4, int(m - kTyre0), 0x0D, 0x93, 0x07, 0x0D, 0x16, 0, 0}));
    if (step < 2) return reply(0x12, bytes({0x6C, step ? 0x01 : 0x03, 0xF3, 0x03}));
    return reply(0x12, m == kKm ? bytes({0x62, 0xF3, 0x03, 0, 0, 0x03, 0xE8}) : bytes({0x62, 0xF3, 0x03, 0x04, 0xB0}));
}
// one step of a read, from the request to the value taken
static bool serve(Session& s, unsigned mask, long long now) {
    if (!s.queued() && !s.queue(mask, now)) return false;
    const Metric m = s.metric();
    const unsigned step = s.step();
    if (!s.begin(mask, now)) return false;
    s.sent(true, now);
    const std::vector<uint8_t> p = answerFor(m, step);
    s.receive(&p[0], p.size(), now + 20);
    Samples out;
    s.take(out, now + 30);
    return true;
}
static unsigned positionOf(int packed) { return unsigned(packed) >> 24; }
static int celsiusOf(int packed) { return int((unsigned(packed) >> 16) & 0xFF) - 64; }
static unsigned millibarOf(int packed) { return unsigned(packed) & 0xFFFF; }

int main() {
    FILE* f = fopen("test-car-dids.cfg", "w");
    fputs("# test\nsoot_g 44BE 0 2 u 15259 1000000 0\nkm_since_regen 44BF 0 4 u 1 1000 0\n"
          "exhaust_c 44EF 0 2 u 31281 1000000 -50\ndiff_mbar 44F8 0 2 u 45777 1000000 -1000\n"
          "ash_g10 44BD 0 2 u 152590 1000000 0\nrpm 5955 0 2 u 1 2 0\n"
          "map_mbar 4841 0 2 u 91554 1000000 0\namb_mbar 4CF0 0 2 u 30518 1000000 0\n"
          "intake_c 47ED 0 2 u 1 10 -273\ncharge_c 4843 0 2 u 1 100 -100\n"
          "rail_bar 4748 0 2 u 45777 1000000 0\nspeed_kmh 4C14 0 2 u 4578 1000000 0\n"
          "torque_nm 48A5 0 2 u 114443 1000000 -2500\nair_kgh 47DC 0 2 u 1 10 0\n"
          "pedal_pct 4236 0 2 u 12207 1000000 0\noil_mbar 4B5E 0 2 u 1 1 0\n"
          "fuel_c 4459 0 2 u 1 100 -50\n"
          "gear_map 0 N\ngear_map 0x0D R\ngear_map 14 P\n", f);
    fclose(f);
    CHECK(table().mask() == 15);
    CHECK(table().has(16) && table().mapGear(0) == dpf_dids::gear_neutral &&
          table().mapGear(13) == dpf_dids::gear_reverse && table().mapGear(14) == dpf_dids::gear_park &&
          table().mapGear(6) == 6);
    CHECK(kCount == 23 && kAll == 8388607u && kInvalid == 8388608u);

    // addresses, identifiers and number of steps
    CHECK(unit(kSoot) == 0x12 && unit(kPressure) == 0x12 && unit(kTyre0) == 0x20 && unit(kTyre3) == 0x20 &&
          unit(kGearboxOil) == 0x18 && unit(kGear) == 0x18);
    CHECK(did(kTyre0) == 0xDCD5 && did(kTyre1) == 0xDCD6 && did(kTyre2) == 0xDCD7 && did(kTyre3) == 0xDCD8);
    CHECK(did(kGearboxOil) == 0xDA12 && did(kGear) == 0xDA2E && did(kSoot) == 0x44BE);
    CHECK(steps(kSoot) == 3 && steps(kTyre0) == 1 && steps(kGear) == 1);

    // the DDE requests stay exactly those of the DPF reader
    std::vector<uint8_t> q0 = request(kSoot, 0), q1 = request(kSoot, 1), q2 = request(kSoot, 2);
    CHECK(q0.size() == 13 && q0[6] == 0x12 && q0[7] == 0 && q0[8] == 4 && q0[9] == 0x2C && q0[10] == 0x03 && q0[11] == 0xF3 && q0[12] == 0x03);
    CHECK(q1.size() == 17 && q1[8] == 8 && q1[9] == 0x2C && q1[10] == 0x01 && q1[13] == 0x44 && q1[14] == 0xBE && q1[15] == 1 && q1[16] == 2);
    CHECK(q2.size() == 12 && q2[8] == 3 && q2[9] == 0x22 && q2[10] == 0xF3 && q2[11] == 0x03);
    CHECK(q0[0] == 0x63 && q0[1] == 0xF0 && q0[2] == 0x31 && q0[3] == 0x01 && q0[4] == 0x0F && q0[5] == 0x0B);
    // tyre and gearbox requests: a single step, the unit's address in the header
    std::vector<uint8_t> t0 = request(kTyre0, 0), t3 = request(kTyre3, 0), g = request(kGearboxOil, 0), n = request(kGear, 0);
    CHECK(t0.size() == 12 && t0[6] == 0x20 && t0[7] == 0 && t0[8] == 3 && t0[9] == 0x22 && t0[10] == 0xDC && t0[11] == 0xD5);
    CHECK(t3.size() == 12 && t3[6] == 0x20 && t3[10] == 0xDC && t3[11] == 0xD8);
    CHECK(g.size() == 12 && g[6] == 0x18 && g[9] == 0x22 && g[10] == 0xDA && g[11] == 0x12);
    CHECK(n.size() == 12 && n[6] == 0x18 && n[10] == 0xDA && n[11] == 0x2E);
    CHECK(t0[0] == 0x63 && t0[1] == 0xF0 && t0[2] == 0x31 && t0[3] == 0x01 && t0[4] == 0x0F && t0[5] == 0x0B);
    CHECK(request(kTyre0, 1).empty() && request(kGear, 1).empty() && request(kSoot, 3).empty());

    // DDE, neschimbat
    Reading r;
    CHECK(decodeReply(kSoot, 0, bytes({0x6C, 0x03, 0xF3, 0x03}), r) == kAck);
    CHECK(decodeReply(kSoot, 2, bytes({0x62, 0xF3, 0x03, 0x04, 0xB0}), r) == kValue && r.value == 18 && r.raw == 1200);
    CHECK(decodeReply(kSoot, 2, bytes({0x7F, 0x22, 0x31}), r) == kRefused && r.nrc == 0x31);   // DDE: refuzul ramane fatal
    CHECK(decodeReply(kSoot, 1, bytes({0x7F, 0x2C, 0x22}), r) == kRefused);
    CHECK(decodeReply(kSoot, 2, bytes({0x7F, 0x22, 0x78}), r) == kPending);
    {   // refuzul unitatii de afisare pe adresa DDE
        const uint8_t hu[] = {0xF0, 0x63, 0x7F, 0x31, 0x22};
        CHECK(decode(kSoot, 2, hu, sizeof hu, r) == kRefused && r.nrc == 0x22);
    }
    // a DDE reply from another address is not accepted
    {
        const std::vector<uint8_t> p = reply(0x20, bytes({0x62, 0xF3, 0x03, 0x04, 0xB0}));
        CHECK(decode(kSoot, 2, &p[0], p.size(), r) == kBad);
    }

    // tyres: the four replies read on the car
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {0xAA, 0xBB, 0xCC, 0x01, 0x01, 0x0D, 0x93, 0x07, 0x0D, 0x16, 0x1D, 0xCE, 0x63,
                                                         0, 0, 0, 0, 0, 0, 0, 0xFF, 0x03, 0x00}), r) == kValue);
    CHECK(positionOf(r.value) == 1 && millibarOf(r.value) == 3475 && celsiusOf(r.value) == 7 && r.raw == 3475 && r.bytes == 23);
    CHECK(decodeReply(kTyre1, 0, uds({0x62, 0xDC, 0xD6}, {0xAA, 0xBB, 0xCC, 0x02, 0x03, 0x0D, 0x7A, 0x08, 0x0D, 0x7A, 0x1E, 0xF9, 0x63,
                                                         0, 0, 0, 0, 0, 0, 0, 0xFF, 0x03, 0x00}), r) == kValue);
    CHECK(positionOf(r.value) == 3 && millibarOf(r.value) == 3450 && celsiusOf(r.value) == 8);
    CHECK(decodeReply(kTyre2, 0, uds({0x62, 0xDC, 0xD7}, {0xAA, 0xBB, 0xCC, 0x03, 0x02, 0x0D, 0x61, 0x08, 0x0D, 0x7A, 0x1F, 0x40, 0x63,
                                                         0, 0, 0, 0, 0, 0, 0, 0xFF, 0x03, 0x00}), r) == kValue);
    CHECK(positionOf(r.value) == 2 && millibarOf(r.value) == 3425 && celsiusOf(r.value) == 8);
    CHECK(decodeReply(kTyre3, 0, uds({0x62, 0xDC, 0xD8}, {0xAA, 0xBB, 0xCC, 0x04, 0x00, 0x0D, 0x93, 0x09, 0x0D, 0xF7, 0x1D, 0x96, 0x62,
                                                         0, 0, 0, 0, 0, 0, 0, 0xFF, 0x03, 0x00}), r) == kValue);
    CHECK(positionOf(r.value) == 0 && millibarOf(r.value) == 3475 && celsiusOf(r.value) == 9);
    // temperatura negativa se pastreaza
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x02, 0x0B, 0xB8, 0xF6, 0x0B, 0xB8, 0, 0}), r) == kValue);
    CHECK(positionOf(r.value) == 2 && millibarOf(r.value) == 3000 && celsiusOf(r.value) == -10);
    // nonsense values are set aside and do not stop the reader
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x01, 0x00, 0x00, 0x07, 0x0D, 0x16, 0, 0}), r) == kSkip);   // presiune 0
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x01, 0xFF, 0xFF, 0x07, 0x0D, 0x16, 0, 0}), r) == kSkip);   // invalida
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x04, 0x0D, 0x93, 0x07, 0x0D, 0x16, 0, 0}), r) == kSkip);   // pozitie 4
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x01, 0x0D, 0x93, 0x7F, 0x0D, 0x16, 0, 0}), r) == kSkip);   // 127 C
    CHECK(decodeReply(kTyre0, 0, uds({0x62, 0xDC, 0xD5}, {1, 2, 3, 4, 0x01, 0x0D}), r) == kSkip);                                 // scurt
    CHECK(decodeReply(kTyre0, 0, bytes({0x62, 0xDC, 0xD6, 1, 2, 3, 4, 0x01, 0x0D, 0x93, 0x07, 0x0D, 0x16, 0, 0}), r) == kBad);    // alt identificator

    // gearbox: oil temperature and gear
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0x00, 0x60}), r) == kValue && r.value == 48 && r.raw == 96);
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0x00, 0xFF}), r) == kValue && r.value == 207);
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0x00, 0x08}), r) == kValue && r.value == -40);
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0x00, 0x07}), r) == kSkip);     // sub -40
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0xFF, 0xFF}), r) == kSkip);     // invalid
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x12, 0x00}), r) == kSkip);           // scurt
    CHECK(decodeReply(kGear, 0, bytes({0x62, 0xDA, 0x2E, 0x00, 0x06}), r) == kValue && r.value == 6);
    CHECK(decodeReply(kGear, 0, bytes({0x62, 0xDA, 0x2E, 0x00, 0x00}), r) == kValue && r.value == 0);
    CHECK(decodeReply(kGear, 0, bytes({0x62, 0xDA, 0x2E, 0x01, 0x00}), r) == kSkip);           // 256
    CHECK(decodeReply(kGearboxOil, 0, bytes({0x62, 0xDA, 0x2E, 0x00, 0x06}), r) == kBad);      // alt identificator

    // refusals of optional units are set aside, not fatal
    CHECK(decodeReply(kTyre0, 0, bytes({0x7F, 0x22, 0x31}), r) == kSkip && r.nrc == 0x31);
    CHECK(decodeReply(kGear, 0, bytes({0x7F, 0x22, 0x22}), r) == kSkip && r.nrc == 0x22);
    CHECK(decodeReply(kGear, 0, bytes({0x7F, 0x22, 0x78}), r) == kPending);
    {
        const uint8_t hu[] = {0xF0, 0x63, 0x7F, 0x31, 0x22};
        CHECK(decode(kTyre0, 0, hu, sizeof hu, r) == kSkip && r.nrc == 0x22);
    }
    // reply from another unit or of a wrong length
    {
        const std::vector<uint8_t> p = reply(0x18, bytes({0x62, 0xDC, 0xD5, 1}));
        CHECK(decode(kTyre0, 0, &p[0], p.size(), r) == kBad);
        std::vector<uint8_t> q = reply(0x20, bytes({0x62, 0xDA, 0x12, 0x00, 0x60}));
        q.pop_back();
        CHECK(decode(kGearboxOil, 0, &q[0], q.size(), r) == kBad);
    }

    // record format: age and value for every metric
    {
        Samples s;
        s.time_ms[kSoot] = 100000; s.value[kSoot] = 18;
        s.time_ms[kTyre0] = 99000; s.value[kTyre0] = packTyre(1, 7, 3475);
        s.time_ms[kGear] = 98500; s.value[kGear] = 6;
        char line[640];
        const int len = s.format(line, sizeof line);
        CHECK(len > 0 && len < 639 && line[len - 1] == '\n');
        CHECK(!strncmp(line, "C1 100000 0 18 -1 0 -1 0 -1 0 1000 ", 35));
        Record rec;
        CHECK(parseRecord(line, rec) && rec.newest == 100000);
        CHECK(rec.has(kSoot) && rec.age[kSoot] == 0 && rec.value[kSoot] == 18 && !rec.has(kKm) && rec.age[kTyre0] == 1000 &&
              rec.value[kTyre0] == packTyre(1, 7, 3475) && rec.time(kTyre0) == 99000 && rec.age[kGear] == 1500 &&
              rec.value[kGear] == 6 && !rec.has(kGearboxOil));
        CHECK(tyrePosition(rec.value[kTyre0]) == 1 && tyreCelsius(rec.value[kTyre0]) == 7 && tyreMillibar(rec.value[kTyre0]) == 3475);
        CHECK(!parseRecord("C1 100000 0 18\n", rec));                 // prea scurt
        CHECK(!parseRecord("S2 100000 0 18 -1 0 -1 0 -1 0 -1 0 -1 0 -1 0 -1 0 -1 0 -1 0\n", rec));
        {
            std::string extra = std::string(line, size_t(len - 1)) + " 5\n";   // un cuvant in plus
            CHECK(!parseRecord(extra.c_str(), rec));
            std::string noend = std::string(line, size_t(len - 1));
            CHECK(!parseRecord(noend.c_str(), rec));
        }
        // longest case: every metric with a large value fits in the buffer
        Samples big;
        for (int i = 0; i < kCount; ++i) { big.time_ms[i] = 900000000000LL - 1000LL * i; big.value[i] = -123456789; }
        big.time_ms[kKm] = 1;
        const int blen = big.format(line, sizeof line);
        CHECK(blen > 0 && blen < 639 && line[blen - 1] == '\n');
        char small[32];
        CHECK(big.format(small, sizeof small) < 0);   // buffer too small: nothing is published
    }

    // the page's request: masks up to 23 bits
    CHECK(parseWant("123456 250 1023\n", 16).mask == 1023);
    CHECK(parseWant("123456 250 8388607\n", 19).mask == 8388607u);
    CHECK(parseWant("123456 250 15\n", 14).mask == 15);
    CHECK(parseWant("123456 250 7\n", 13).mask == 7);
    CHECK(parseWant("123456 250 8388608\n", 19).mask == unsigned(kInvalid));
    CHECK(parseWant("123456 250 0\n", 13).mask == unsigned(kInvalid));
    CHECK(parseWant("123456 250 01\n", 14).mask == unsigned(kInvalid));
    CHECK(parseWant("123456 251 7\n", 13).mask == unsigned(kInvalid));
    CHECK(parseWant("123456 250 7", 12).mask == unsigned(kInvalid));
    // the gear is read the most often; the gearbox oil, the km since the regeneration and the tyres less and less often
    CHECK(period(kGear) == 1000 && period(kGear) < period(kGearboxOil) && period(kGearboxOil) < period(kKm) &&
          period(kKm) >= 60000 && period(kTyre0) >= 300000 && period(kTyre3) == period(kTyre0));
    CHECK(period(kSoot) == 30000 && period(kExhaust) == 5000 && period(kPressure) == 3000);
    CHECK(Demand(1023, 1000).at(1100) == 1023 && Demand(1023, 1000).at(1600) == 0 && Demand(1023, 1000).at(900) == unsigned(kInvalid));

    // session: a refused optional read does not stop the reader, it waits
    {
        Session s;
        const unsigned mask = bit(kTyre0) | bit(kGear) | bit(kSoot);
        long long now = 10000;
        CHECK(s.queue(bit(kGear), now) && s.metric() == kGear && s.step() == 0);
        CHECK(s.begin(bit(kGear), now));
        s.sent(true, now);
        std::vector<uint8_t> p = reply(0x18, bytes({0x7F, 0x22, 0x31}));
        s.receive(&p[0], p.size(), now + 50);
        CHECK(s.status() == kOk && !s.queued());
        Samples out;
        CHECK(!s.take(out, now + 60));
        CHECK(s.event().skips == 1 && s.event().skip_id == 0xDA2E && s.event().skip_nrc == 0x31);
        // other reads carry on, the gear waits 30 s
        now += 400;
        CHECK(s.queue(mask, now) && s.metric() == kSoot);   // soot comes after the gear in the cycle
        CHECK(s.begin(mask, now));
        s.sent(true, now);
        std::vector<uint8_t> a = reply(0x12, bytes({0x6C, 0x03, 0xF3, 0x03}));
        s.receive(&a[0], a.size(), now + 30);
        CHECK(s.status() == kOk && s.queued() && s.step() == 1);
        CHECK(!s.queue(bit(kGear), now + 100));                      // not ready, already being read
    }
    {
        Session s;
        long long now = 10000;
        // only the gear is asked for and it is set aside: nothing to read until the pause ends
        CHECK(s.queue(bit(kGear), now) && s.begin(bit(kGear), now));
        s.sent(true, now);
        std::vector<uint8_t> p = reply(0x18, bytes({0x7F, 0x22, 0x31}));
        s.receive(&p[0], p.size(), now + 10);
        CHECK(!s.queue(bit(kGear), now + 1000));
        CHECK(!s.queue(bit(kGear), now + 4000));
        CHECK(s.queue(bit(kGear), now + 6000));             // prima pauza: 5 s
        // a doua refuzare: pauza de 15 s
        CHECK(s.begin(bit(kGear), now + 6000));
        s.sent(true, now + 6000);
        s.receive(&p[0], p.size(), now + 6010);
        CHECK(s.status() == kOk && s.event().skips == 2);
        CHECK(!s.queue(bit(kGear), now + 6010 + 14000));
        CHECK(s.queue(bit(kGear), now + 6010 + 16000));
        // a good value is taken as usual
        const long long t = now + 6010 + 16000;
        CHECK(s.begin(bit(kGear), t));
        s.sent(true, t);
        std::vector<uint8_t> v = reply(0x18, bytes({0x62, 0xDA, 0x2E, 0x00, 0x05}));
        s.receive(&v[0], v.size(), t + 20);
        Samples out;
        CHECK(s.take(out, t + 30) && out.value[kGear] == 5 && out.time_ms[kGear] == t + 20);
        CHECK(s.status() == kOk);
    }
    {   // DDE refuzat: ca la DPF, fatal
        Session s;
        long long now = 10000;
        CHECK(s.queue(bit(kSoot), now) && s.begin(bit(kSoot), now));
        s.sent(true, now);
        std::vector<uint8_t> p = reply(0x12, bytes({0x7F, 0x2C, 0x31}));
        s.receive(&p[0], p.size(), now + 10);
        CHECK(s.status() == kExchange);
    }
    {   // raspuns prost de la o unitate optionala: pus deoparte; de la DDE: fatal
        Session s;
        long long now = 10000;
        CHECK(s.queue(bit(kTyre1), now) && s.begin(bit(kTyre1), now));
        s.sent(true, now);
        std::vector<uint8_t> p = reply(0x20, bytes({0x62, 0xDC, 0xD5, 1}));   // alt identificator
        s.receive(&p[0], p.size(), now + 10);
        CHECK(s.status() == kOk && s.event().skips == 1);
        Session d;
        CHECK(d.queue(bit(kSoot), now) && d.begin(bit(kSoot), now));
        d.sent(true, now);
        std::vector<uint8_t> q = reply(0x12, bytes({0x6C, 0x01, 0xF3, 0x03}));   // ack de la alt pas
        d.receive(&q[0], q.size(), now + 10);
        CHECK(d.status() == kExchange);
    }
    {   // no reply at all is still fatal, also for an optional unit
        Session s;
        long long now = 10000;
        CHECK(s.queue(bit(kTyre0), now) && s.begin(bit(kTyre0), now));
        s.sent(true, now);
        CHECK(!s.check(now + kReplyMs + 1) && s.status() == kExchange);
    }
    {   // extra N47 DDE metrics: decoded via F303, and refusals are optional (putAside, never fatal)
        Reading xr;
        CHECK(did(kRpm) == 0x5955 && did(kMap) == 0x4841 && did(kAmbient) == 0x4CF0 && did(kOilPressure) == 0x4B5E);
        CHECK(decodeReply(kRpm, 2, bytes({0x62, 0xF3, 0x03, 0x10, 0xCC}), xr) == kValue && xr.value == 2150);
        CHECK(decodeReply(kMap, 2, bytes({0x62, 0xF3, 0x03, 0x66, 0x67}), xr) == kValue && xr.value == 2400);
        CHECK(decodeReply(kOilPressure, 1, bytes({0x7F, 0x2C, 0x31}), xr) == kSkip && xr.nrc == 0x31);
        Session xs;
        long long now = 10000;
        CHECK(xs.queue(bit(kOilPressure), now) && xs.begin(bit(kOilPressure), now));
        xs.sent(true, now);
        std::vector<uint8_t> ack0 = reply(0x12, bytes({0x6C, 0x03, 0xF3, 0x03}));
        xs.receive(&ack0[0], ack0.size(), now + 10);
        CHECK(xs.status() == kOk && xs.queued() && xs.step() == 1);
        CHECK(xs.begin(bit(kOilPressure), now + 20));
        xs.sent(true, now + 20);
        std::vector<uint8_t> nrc = reply(0x12, bytes({0x7F, 0x2C, 0x31}));
        xs.receive(&nrc[0], nrc.size(), now + 30);
        CHECK(xs.status() == kOk && xs.event().skips == 1 && xs.event().skip_id == 0x4B5E);
    }
    {   // all 23 metrics take turns when all are asked for
        Session s;
        long long now = 10000;
        unsigned seen = 0;
        for (int round = 0; round < 300 && seen != unsigned(kAll); ++round) {
            if (!s.queued() && !s.queue(kAll, now)) { now += 300; continue; }
            seen |= bit(s.metric());
            serve(s, kAll, now);
            now += 300;
            if (s.status() != kOk) break;
        }
        CHECK(seen == unsigned(kAll) && s.status() == kOk);
    }
    {   // the gear has priority: when due it goes first, even if others have waited longer
        Session s;
        const unsigned mask = bit(kSoot) | bit(kGearboxOil) | bit(kGear);
        CHECK(s.queue(mask, 10000) && s.metric() == kGear);
        CHECK(s.begin(mask, 10000));
        s.sent(true, 10000);
        const std::vector<uint8_t> p = answerFor(kGear, 0);
        s.receive(&p[0], p.size(), 10020);
        Samples out;
        CHECK(s.take(out, 10030) && out.value[kGear] == 4);
        // pana la urmatoarea scadenta a treptei (1 s) se citesc celelalte
        CHECK(s.queue(mask, 10400) && s.metric() == kSoot);
        // a DPF read that has started is not interrupted by the gear, however overdue
        CHECK(s.begin(mask, 10400));
        s.sent(true, 10400);
        const std::vector<uint8_t> a = answerFor(kSoot, 0);
        s.receive(&a[0], a.size(), 10420);
        CHECK(s.queued() && s.metric() == kSoot && s.step() == 1);
        CHECK(!s.queue(mask, 11500));    // already being read: the gear waits for the last step
    }
    {   // a wheel with no value yet: 5 s, 15 s, then every 30 s; one that has had a value waits longer
        Session s;
        const std::vector<uint8_t> no = reply(0x20, bytes({0x7F, 0x22, 0x31})), yes = answerFor(kTyre0, 0);
        long long now = 10000;
        const long long first[] = {5000, 15000, 30000, 30000, 30000, 30000}, later[] = {5000, 15000, 60000, 120000, 300000};
        for (int i = 0; i < 6; ++i) {
            CHECK(s.queue(bit(kTyre0), now) && s.begin(bit(kTyre0), now));
            s.sent(true, now);
            s.receive(&no[0], no.size(), now + 10);
            CHECK(!s.queue(bit(kTyre0), now + 10 + first[i] - 1000));
            now += 10 + first[i];
        }
        CHECK(s.queue(bit(kTyre0), now) && s.begin(bit(kTyre0), now));
        s.sent(true, now);
        s.receive(&yes[0], yes.size(), now + 10);
        Samples out;
        CHECK(s.take(out, now + 20));
        now += 10 + 300000;
        for (int i = 0; i < 5; ++i) {
            CHECK(s.queue(bit(kTyre0), now) && s.begin(bit(kTyre0), now));
            s.sent(true, now);
            s.receive(&no[0], no.size(), now + 10);
            CHECK(!s.queue(bit(kTyre0), now + 10 + later[i] - 1000));
            now += 10 + later[i];
        }
        CHECK(s.status() == kOk);
    }

    {   // the schedule: gear every second, DPF every 3 to 30 s, gearbox oil every 3 s, tyres rarely
        Session s;
        const unsigned mask = bit(kSoot) | bit(kExhaust) | bit(kTyre0) | bit(kTyre1) | bit(kTyre2) | bit(kTyre3) |
                              bit(kGearboxOil) | bit(kGear);
        unsigned reads[kCount] = {};
        long long now = 10000;
        for (; now < 22000 && s.status() == kOk; now += 50) {
            if (!s.queued() && !s.queue(mask, now)) continue;
            const Metric m = s.metric();
            const bool last = s.step() + 1 == steps(m);
            if (serve(s, mask, now) && last) ++reads[m];
        }
        CHECK(s.status() == kOk);
        CHECK(reads[kGear] >= 8 && reads[kGear] <= 13);           // la ~1 s, cu prioritate
        CHECK(reads[kSoot] == 1 && reads[kExhaust] >= 2 && reads[kExhaust] <= 3);
        CHECK(reads[kGearboxOil] >= 3 && reads[kGearboxOil] <= 5);
        for (int i = kTyre0; i <= kTyre3; ++i) CHECK(reads[i] == 1);   // the second read comes only later
        CHECK(reads[kKm] == 0 && reads[kPressure] == 0);                 // what is not asked for is not read
    }

    {   // the 30 s summary in the reader's log
        Stats st;
        st.restart(1000);
        st.read(kGear, 300);
        st.read(kGear, 500);
        Samples sm;
        sm.time_ms[kGear] = 30500;
        char line[256];
        CHECK(!st.due(20000) && st.due(31000));
        CHECK(st.format(line, sizeof line, 31000, sm, bit(kGear) | bit(kSoot)) > 0);
        CHECK(strstr(line, "window=30s") && strstr(line, "gear:2/400/500/500") && strstr(line, "soot:0/0/0/-1") && !strstr(line, "tyre"));
        st.restart(31000);
        CHECK(!st.due(40000) && st.format(line, sizeof line, 61000, sm, bit(kGear)) > 0 && strstr(line, "gear:0/0/0/30500"));
        char tiny[16];
        CHECK(st.format(tiny, sizeof tiny, 61000, sm, bit(kGear)) == -1);
    }

    printf("%d checks, %d failures\n", total, fails);
    return fails ? 1 : 0;
}
