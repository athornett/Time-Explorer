// te_core.h - the Time Explorer models, shared by the GUI (TimeExplorer.exe) and the console
// program (TimeExplorerCLI.exe). No input/output here: only the trained networks and the physics.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "model_data.h"

namespace te {

const double C_KMS = 299792.458;     // speed of light, km/s
const double GYR = 977.792;          // 1/H0 in Gyr for H0 in km/s/Mpc
const double MPC_GLY = 3.26156e-3;   // 1 Mpc in billions of light-years
const double ORAD_H2 = 4.18e-5;      // radiation density Omega_r h^2 (CMB 2.7255 K + 3 neutrinos)
const double G = 6.67430e-11, C = 299792458.0, HBAR = 1.054571817e-34;
const double T_P = std::sqrt(HBAR * G / std::pow(C, 5));
const double GM_EARTH = 3.986004418e14, R_EARTH = 6.371e6, GM_SUN = 1.32712440018e20, AU = 1.495978707e11;
const double M_SUN = 1.98892e30, YEAR = 365.25 * 86400.0, DAY = 86400.0;
const double PI = 3.14159265358979323846;
const double PLANCK_AGE = 13.787, PLANCK_AGE_ERR = 0.020;

// ------------------------------------------------------------------------- the trained network
struct Net {
    const double *W1, *B1, *W2, *B2, *W3, *B3;
    double a, n, H0;
    int width;
    double f(double s) const {  // MLP: 1 -> width (tanh) -> width (tanh) -> 1
        double h1[64], h2[64];
        for (int i = 0; i < width; ++i) h1[i] = std::tanh(W1[i] * s + B1[i]);
        for (int i = 0; i < width; ++i) {
            double acc = B2[i];
            for (int j = 0; j < width; ++j) acc += W2[i * width + j] * h1[j];
            h2[i] = std::tanh(acc);
        }
        double out = B3[0];
        for (int j = 0; j < width; ++j) out += W3[j] * h2[j];
        return out;
    }
    double inside(double z) const {
        double s = std::log1p(std::min(z, ZMAX));
        return a * s + f(s) - f(0.0);
    }
    // E(z) = H(z)/H0. Learned freely for z <= 2.4; beyond the data E^2 = A(1+z)^(2n) + Omega_r(1+z)^4.
    double E(double z) const {
        if (z <= ZMAX) return std::exp(inside(z));
        double orad = ORAD_H2 / ((H0 / 100) * (H0 / 100));
        double Emax2 = std::exp(2 * inside(ZMAX));
        double A = Emax2 - orad * std::pow(1 + ZMAX, 4);
        double x = (1 + z) / (1 + ZMAX);
        return std::sqrt(A * std::pow(x, 2 * n) + orad * std::pow(1 + z, 4));
    }
};

// A tabulated ensemble member (network output stored on a fine grid) with the same tail.
struct Member {
    const double* Eg;
    double H0, n;
    double E(double z) const {
        double zc = std::min(z, ZMAX);
        int i = int(std::upper_bound(ZGRID, ZGRID + NGRID, zc) - ZGRID) - 1;
        i = std::max(0, std::min(i, NGRID - 2));
        double t = (zc - ZGRID[i]) / (ZGRID[i + 1] - ZGRID[i]);
        double e = Eg[i] * (1 - t) + Eg[i + 1] * t;
        if (z <= ZMAX) return e;
        double orad = ORAD_H2 / ((H0 / 100) * (H0 / 100));
        double Emax = Eg[NGRID - 1];
        double A = Emax * Emax - orad * std::pow(1 + ZMAX, 4);
        double x = (1 + z) / (1 + ZMAX);
        return std::sqrt(A * std::pow(x, 2 * n) + orad * std::pow(1 + z, 4));
    }
};

inline Net net_for(int v) {
#define TE_NETV(k) Net{V##k##_W1, V##k##_B1, V##k##_W2, V##k##_B2, V##k##_W3, V##k##_B3, V##k##_A, V##k##_N, V##k##_H0, \
                       int(sizeof(V##k##_B1) / sizeof(double))}
    if (v == 0) return TE_NETV(0);
    if (v == 1) return TE_NETV(1);
    return TE_NETV(2);
}
inline std::vector<Member> members_for(int v) {
    std::vector<Member> m;
#define TE_MEMV(k) \
    for (int i = 0; i < V##k##_NMEM; ++i) m.push_back({V##k##_MEM_E + i * NGRID, V##k##_MEM_H0[i], V##k##_MEM_N[i]});
    if (v == 0) { TE_MEMV(0) } else if (v == 1) { TE_MEMV(1) } else { TE_MEMV(2) }
    return m;
}

// Integrals in u = ln(1+z) (smooth, handles z up to ~1e5), Simpson's rule.
template <class M> double integ(const M& m, double z1, bool time) {
    if (z1 <= 0) return 0;
    const int N = 4000;
    double u1 = std::log1p(z1), h = u1 / N, sum = 0;
    for (int i = 0; i <= N; ++i) {
        double u = i * h, z = std::expm1(u);
        double f = time ? 1.0 / m.E(z) : std::exp(u) / m.E(z);   // dz = (1+z) du
        sum += f * (i == 0 || i == N ? 1 : (i % 2 ? 4 : 2));
    }
    return sum * h / 3;
}
template <class M> double lookback_gyr(const M& m, double z) { return integ(m, z, true) * GYR / m.H0; }
template <class M> double age_gyr(const M& m) { return lookback_gyr(m, 1e5) + 0.5 / m.E(1e5) * GYR / m.H0; }
template <class M> double dc_gly(const M& m, double z) { return integ(m, z, false) * C_KMS / m.H0 * MPC_GLY; }
// Deceleration parameter q = dlnH/dln(1+z) - 1. Tabulated members need a wider step (h) than the network.
template <class M> double q_of(const M& m, double z, double h = 1e-4) {
    double u = std::log1p(z);
    double lp = std::log(m.E(std::expm1(u + h))), lm = std::log(m.E(std::expm1(std::max(0.0, u - h))));
    return (lp - lm) / (u + h - std::max(0.0, u - h)) - 1;
}
// Redshift where the expansion started to accelerate (q changes sign), NaN if not found in 0..2.
template <class M> double z_accel(const M& m, double h = 1e-4) {
    double lo = 0.01, hi = 2.0;
    if (q_of(m, lo, h) >= 0) return NAN;
    for (int i = 0; i < 60; ++i) { double mid = 0.5 * (lo + hi); (q_of(m, mid, h) < 0 ? lo : hi) = mid; }
    return lo;
}

struct Range { double lo, med, hi; };
inline Range pct(std::vector<double> x) {
    x.erase(std::remove_if(x.begin(), x.end(), [](double v) { return !std::isfinite(v); }), x.end());
    if (x.empty()) return {NAN, NAN, NAN};
    std::sort(x.begin(), x.end());
    auto q = [&](double p) { double k = p * (x.size() - 1); size_t i = size_t(k); double t = k - i;
                             return i + 1 < x.size() ? x[i] * (1 - t) + x[i + 1] * t : x[i]; };
    return {q(0.16), q(0.5), q(0.84)};
}
template <class F> Range ens(int v, F fn) {
    std::vector<double> x;
    for (auto& m : members_for(v)) x.push_back(fn(m));
    return pct(x);
}

// ------------------------------------------------------------------------- cosmology results
struct Summary {
    double H0, age, tdata, n, zt, q0;   // best-fit network (fitted to the real, unperturbed data)
    Range rH0, rage, rtdata, rn, rzt;   // 16-84% across the ensemble
    int nmem;
};
inline Summary summary(int v) {
    Net n = net_for(v);
    Summary s{};
    s.H0 = n.H0; s.age = age_gyr(n); s.tdata = lookback_gyr(n, ZMAX); s.n = n.n; s.zt = z_accel(n); s.q0 = q_of(n, 0.0);
    s.rH0 = ens(v, [](const Member& m) { return m.H0; });
    s.rage = ens(v, [](const Member& m) { return age_gyr(m); });
    s.rtdata = ens(v, [](const Member& m) { return lookback_gyr(m, ZMAX); });
    s.rn = ens(v, [](const Member& m) { return m.n; });
    s.rzt = ens(v, [](const Member& m) { return z_accel(m); });
    s.nmem = int(members_for(v).size());
    return s;
}

struct ZInfo { double z, H, lookback, age_then, dc, d_emit, q; Range rdc, rlookback; };
inline ZInfo at_z(int v, double z) {
    Net n = net_for(v);
    ZInfo r{};
    r.z = z; r.H = n.H0 * n.E(z); r.lookback = lookback_gyr(n, z); r.age_then = age_gyr(n) - r.lookback;
    r.dc = dc_gly(n, z); r.d_emit = r.dc / (1 + z); r.q = q_of(n, z);
    r.rdc = ens(v, [&](const Member& m) { return dc_gly(m, z); });
    r.rlookback = ens(v, [&](const Member& m) { return lookback_gyr(m, z); });
    return r;
}

// Lookback time and comoving distance on a grid of redshifts (cumulative integration, for plotting).
struct History { std::vector<double> z, lookback, dc; };
template <class M> History history(const M& m, double zmax, int npts) {
    History h;
    const int N = 6000;
    double u1 = std::log1p(zmax), du = u1 / N, t = 0, d = 0;
    double ft0 = 1 / m.E(0), fd0 = ft0;
    std::vector<double> zz(N + 1), tt(N + 1), dd(N + 1);
    zz[0] = 0; tt[0] = 0; dd[0] = 0;
    for (int i = 1; i <= N; ++i) {
        double u = i * du, z = std::expm1(u), e = m.E(z);
        double ft = 1 / e, fd = std::exp(u) / e;
        t += 0.5 * (ft + ft0) * du; d += 0.5 * (fd + fd0) * du;
        ft0 = ft; fd0 = fd;
        zz[i] = z; tt[i] = t * GYR / m.H0; dd[i] = d * C_KMS / m.H0 * MPC_GLY;
    }
    for (int k = 0; k < npts; ++k) {
        int i = int(std::lround(double(k) / (npts - 1) * N));
        h.z.push_back(zz[i]); h.lookback.push_back(tt[i]); h.dc.push_back(dd[i]);
    }
    return h;
}

inline bool write_csv(FILE* f, int v) {
    if (!f) return false;
    Net n = net_for(v);
    double age = age_gyr(n);
    std::fprintf(f, "z,H_km_s_Mpc,lookback_Gyr,age_then_Gyr,comoving_Gly,distance_at_emission_Gly,q\n");
    for (int i = 0; i <= 400; ++i) {
        double z = (i <= 240) ? i * 0.01 : 2.4 + (i - 240) * (17.6 / 160);
        double lb = lookback_gyr(n, z), dc = dc_gly(n, z);
        std::fprintf(f, "%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%.4f\n", z, n.H0 * n.E(z), lb, age - lb, dc, dc / (1 + z), q_of(n, z));
    }
    return true;
}

// ------------------------------------------------------------------------- discovered laws of time
// Clock in a circular orbit at altitude alt_km against a clock on the equator, in microseconds per day.
struct ClockGain { double speed, total, from_speed, from_gravity, period_h; };
inline ClockGain clock_gain(double alt_km) {
    double r = R_EARTH + alt_km * 1e3, v = std::sqrt(GM_EARTH / r), vg = 465.1;
    auto rate = [](double v_, double r_) { return std::sqrt(1 - v_ * v_ / (C * C) - 2 * GM_EARTH / (r_ * C * C)); };
    double ground = rate(vg, R_EARTH);
    ClockGain g;
    g.speed = v;
    g.total = (rate(v, r) / ground - 1) * DAY * 1e6;
    g.from_speed = (rate(v, R_EARTH) / ground - 1) * DAY * 1e6;   // speed changed, height unchanged
    g.from_gravity = (rate(vg, r) / ground - 1) * DAY * 1e6;      // height changed, speed unchanged
    g.period_h = 2 * PI * r / v / 3600;
    return g;
}
inline double kepler_period_s(double mass_sun, double a_au) {
    return 2 * PI * std::sqrt(std::pow(a_au * AU, 3) / (GM_SUN * mass_sun));
}
struct BHScales { double ts, tq, te, inv1, inv2; };
inline BHScales black_hole_scales(double msun) {
    double M = msun * M_SUN;
    BHScales b;
    b.ts = 2 * G * M / std::pow(C, 3);
    b.tq = PI * HBAR / (2 * M * C * C);
    b.te = 5120 * PI * G * G * M * M * M / (HBAR * std::pow(C, 4));
    b.inv1 = b.ts * b.tq / (T_P * T_P);
    b.inv2 = b.te * b.tq * b.tq * b.tq / std::pow(T_P, 4);
    return b;
}
inline double arrow_network(double w) { return 1 / (1 + std::exp(-(ARROW_SLOPE * w + ARROW_ICPT))); }
inline double arrow_theory(double w) { return 1 / (1 + std::exp(-w)); }

}  // namespace te
