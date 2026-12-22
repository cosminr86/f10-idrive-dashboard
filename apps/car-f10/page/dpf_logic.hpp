// DPF monitor. Pure logic, C++03, read only (UDS 0x22). The DIDs come from dpf-dids.cfg.
#ifndef DPF_LOGIC_HPP
#define DPF_LOGIC_HPP

namespace dpf {

// value = raw * scale + offset
inline bool decode(const unsigned char* data, int len, int first, int bytes, bool is_signed,
                   double scale, double offset, double* out) {
    if (!data || !out || first < 0 || bytes < 1 || bytes > 4 || first + bytes > len) return false;
    unsigned long raw = 0;
    for (int i = 0; i < bytes; ++i) raw = (raw << 8) | data[first + i];
    double v = double(raw);
    if (is_signed) {
        double span = 1.0;
        for (int i = 0; i < bytes; ++i) span *= 256.0;
        if (v >= span / 2) v -= span;
    }
    *out = v * scale + offset;
    return true;
}

enum State { DPF_UNKNOWN, DPF_OK, DPF_FILLING, DPF_FULL, DPF_REGEN };

// BMW publishes no limit for the N47. Owners report the calculated soot mass sitting near 40 g on a healthy 520d and
// regeneration refusing to start around 45 g; a regeneration burns at 550-650 C before the filter.
struct Config {
    double filling_g;
    double full_g;
    double regen_exhaust_c;   // heuristic used when there is no DID for the regeneration state
    Config() : filling_g(35.0), full_g(45.0), regen_exhaust_c(570.0) {}
};

struct Sample {
    bool has_soot;    double soot_g;
    bool has_flag;    bool regen_flag;
    bool has_exhaust; double exhaust_c;
};

inline State classify(const Config& c, const Sample& s) {
    if (s.has_flag) { if (s.regen_flag) return DPF_REGEN; }
    else if (s.has_exhaust && s.exhaust_c >= c.regen_exhaust_c) return DPF_REGEN;
    if (!s.has_soot || s.soot_g < 0) return DPF_UNKNOWN;
    if (s.soot_g >= c.full_g) return DPF_FULL;
    if (s.soot_g >= c.filling_g) return DPF_FILLING;
    return DPF_OK;
}

}
#endif
