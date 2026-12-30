// On a Mac only: `sinf` and `cosf` as glibc rounds them, in the place of Apple's. AzerothCore turns models with
// them, and a floor is off by its last digit where the two differ (see src/sight/angle.blood).
//
// After `sincosf.h` of Arm's optimized-routines (Copyright (c) 2018 Arm Limited, MIT), which glibc ships. Not
// ported: angles of 120 and more, which no model is turned by.
#include <cmath>
#include <cstdint>
#include <cstring>

static double arc(double x, double x2, bool back, bool cosine) {
    if (!cosine) {
        double x3 = x * x2, s1 = 0x1.1107605230bc4p-7 + x2 * -0x1.994eb3774cf24p-13;
        return x + x3 * -0x1.555545995a603p-3 + x3 * x2 * s1;
    }
    double x4 = x2 * x2, c2 = -0x1.6c087e89a359dp-10 + x2 * 0x1.99343027bf8c3p-16, c1 = 0x1p0 + x2 * -0x1.ffffffd0c621cp-2;
    double c = c1 + x4 * 0x1.55553e1068f19p-5 + x4 * x2 * c2;
    return back ? -c : c;
}

static float turn(float y, bool cosine) {
    double x = y; float size = std::fabs(y); uint32_t lead; std::memcpy(&lead, &size, 4); lead >>= 20;
    if (lead < 0x3f490fdbu >> 20) {
        if (lead < 0x39800000u >> 20) return cosine ? 1.0f : y;
        return float(arc(x, x * x, false, cosine));
    }
    if (!(size < 120.0f)) return float(cosine ? std::cos(x) : std::sin(x));
    int32_t n = (int32_t(x * 0x1.45F306DC9C883p+23) + 0x800000) >> 24;
    double r = x - n * 0x1.921FB54442D18p0, s = (n & 3) == 1 || (n & 3) == 2 ? -r : r;
    return float(arc(s, r * r, n & 2, bool(n & 1) != cosine));
}

extern "C" float sinf(float y) { return turn(y, false); }
extern "C" float cosf(float y) { return turn(y, true); }
