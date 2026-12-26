// TimeExplorerCLI.exe - console version of the Time Explorer program (the window version is
// TimeExplorerGUI.cpp, built as TimeExplorer.exe). Both use the same models in te_core.h.
//
//  * Cosmology without a model (follow-up experiment): the neural networks that learned the expansion
//    history of the Universe directly from supernovae, DESI BAO, cosmic chronometers and the CMB.
//    The best-fit network is evaluated exactly (its trained weights are compiled in); the ensemble of
//    networks fitted to resampled data gives the uncertainty ranges.
//  * Laws of time the system discovered: clock rate (speed + gravity), Kepler's law, black-hole and
//    quantum time-scales with their Planck-time invariants, and the arrow of time.
//
// Build:  g++ -O2 -std=c++17 -static -o TimeExplorerCLI.exe TimeExplorer.cpp
// Usage:  TimeExplorerCLI.exe                 interactive menu
//         TimeExplorerCLI.exe age [v]         age of the Universe (v = 1,2,3 data combination)
//         TimeExplorerCLI.exe z <z> [v]       everything about redshift z
//         TimeExplorerCLI.exe csv <file> [v]  table of H(z), distances and times, 0 <= z <= 20
//         TimeExplorerCLI.exe selftest        compare against the Python reference values
//         TimeExplorerCLI.exe version
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

#include "te_core.h"
#include "version.h"   // TE_VERSION, written by time_explorer/release.py

#define TE_PRINTF std::printf

namespace {
using namespace te;

void show(const char* label, double best, Range r, const char* unit, int prec = 3) {
    std::printf("  %-44s %.*f %s   (ensemble 16-84%%: %.*f to %.*f)\n", label, prec, best, unit, prec, r.lo, prec, r.hi);
}

// ------------------------------------------------------------------------- cosmology commands
void cosmo_summary(int v) {
    Summary s = summary(v);
    std::printf("\nData: %s\n", VAR_DESC[v]);
    std::printf("Neural network evaluated with its trained weights; ranges from %d networks fitted to resampled data.\n\n",
                s.nmem);
    show("Hubble constant H0", s.H0, s.rH0, "km/s/Mpc", 2);
    show("Age of the Universe", s.age, s.rage, "billion years");
    show("Time since z = 2.4 (fixed by data alone)", s.tdata, s.rtdata, "billion years");
    if (v > 0)
        show("Early-Universe exponent n (1.5 = matter)", s.n, s.rn, "", 3);
    else
        std::printf("  Early-Universe exponent n: not measured without the CMB (assumed matter-like, 1.5)\n");
    show("Expansion began accelerating at redshift", s.zt, s.rzt, "", 2);
    std::printf("  Deceleration parameter today q0             %.3f (negative = accelerating)\n", s.q0);
}

void cosmo_z(double z, int v) {
    ZInfo r = at_z(v, z);
    std::printf("\nRedshift z = %g   (data: %s)\n", z, VAR_NAME[v]);
    if (z > ZMAX) std::printf("  Note: z > %.1f is beyond the observations; the network's learned early-Universe law is used.\n", ZMAX);
    std::printf("  Expansion rate H(z)                      %.2f km/s/Mpc\n", r.H);
    std::printf("  Light-travel time (lookback)             %.4f billion years\n", r.lookback);
    std::printf("  Age of the Universe when light left      %.4f billion years\n", r.age_then);
    std::printf("  Distance to the object today (comoving)  %.3f billion light-years\n", r.dc);
    std::printf("  Distance when the light left             %.3f billion light-years\n", r.d_emit);
    std::printf("  Light-travel distance                    %.3f billion light-years\n", r.lookback);
    std::printf("  Deceleration parameter q(z)              %.3f\n", r.q);
    std::printf("  (comoving distance across the ensemble:  %.3f to %.3f billion light-years)\n", r.rdc.lo, r.rdc.hi);
}

void cosmo_csv(const char* path, int v) {
    FILE* f = std::fopen(path, "w");
    if (!f) { std::printf("Cannot write %s\n", path); return; }
    write_csv(f, v);
    std::fclose(f);
    std::printf("Wrote %s (data: %s)\n", path, VAR_NAME[v]);
}

// ------------------------------------------------------------------------- discovered laws of time
void clock_rate() {
    std::printf("\nClock rate discovered by the network:  (dtau/dt)^2 = 1 - v^2/c^2 - 2GM/(r c^2)\n");
    std::printf("Coefficients as read directly from the network: %.3f, %.3f, %.3f (exact: 1, -1, -2)\n",
                DIL_XI[0], DIL_XI[1], DIL_XI[2]);
    double alt;
    std::printf("Altitude above Earth's surface in km (GPS: 20184): ");
    if (!(std::cin >> alt)) return;
    if (alt < 0) { std::printf("  Please give an altitude of 0 km or more.\n"); return; }
    ClockGain g = clock_gain(alt);
    std::printf("  Circular-orbit speed %.0f m/s. A clock there gains %.2f microseconds per day on a clock on the ground.\n",
                g.speed, g.total);
    std::printf("  (GPS satellites, measured: about 38.6 microseconds per day.)\n");
}

void kepler() {
    double mass_sun, a_au;
    std::printf("\nKepler's law rediscovered from 17 real orbits:  T = 2 pi sqrt(a^3 / GM)\n");
    std::printf("Central mass in solar masses (Sun 1; Sgr A* 4.152e6): ");
    if (!(std::cin >> mass_sun)) return;
    if (mass_sun <= 0) { std::printf("  Please give a mass greater than 0.\n"); return; }
    std::printf("Semi-major axis in AU (Earth 1; star S2 1026.4): ");
    if (!(std::cin >> a_au)) return;
    if (a_au <= 0) { std::printf("  Please give a distance greater than 0.\n"); return; }
    double T = kepler_period_s(mass_sun, a_au);
    std::printf("  Orbital period: %.4f years (%.2f days)\n", T / YEAR, T / DAY);
}

void black_hole() {
    double msun;
    std::printf("\nTime-scales of a mass M, as learned, and the invariants found between them.\n");
    std::printf("Mass in solar masses (Planck mass = 1.094e-38): ");
    if (!(std::cin >> msun)) return;
    if (msun <= 0) { std::printf("  Please give a mass greater than 0.\n"); return; }
    BHScales b = black_hole_scales(msun);
    std::printf("  Horizon light-crossing time t_s   = %.4e s\n", b.ts);
    std::printf("  Quantum speed limit t_QSL         = %.4e s\n", b.tq);
    std::printf("  Hawking lifetime t_evap           = %.4e s = %.4e years (untested theory)\n", b.te, b.te / YEAR);
    std::printf("  Invariant t_s * t_QSL / t_P^2     = %.10f   (discovered: pi = %.10f, for every mass)\n", b.inv1, PI);
    std::printf("  Invariant t_evap * t_QSL^3 / t_P^4 = %.6f (discovered: 640 pi^4 = %.6f)\n", b.inv2, 640 * std::pow(PI, 4));
}

void arrow() {
    double w;
    std::printf("\nArrow of time. The network learned: ln(P_forward/P_backward) = %.3f W/kT %+.3f  (theory: W/kT)\n",
                ARROW_SLOPE, ARROW_ICPT);
    std::printf("Dissipated work W in units of kT (e.g. 0.5, 2, 5): ");
    if (!(std::cin >> w)) return;
    std::printf("  Probability the movie runs forward: network %.4f, theory %.4f\n", arrow_network(w), arrow_theory(w));
}

int pick_variant() {
    std::printf("Data combination:\n");
    for (int i = 0; i < NVAR; ++i) std::printf("  %d  %s\n", i + 1, VAR_DESC[i]);
    std::printf("Choose 1-%d [2]: ", NVAR);
    std::string s;
    std::cin >> s;
    int v = std::atoi(s.c_str());
    return (v >= 1 && v <= NVAR) ? v - 1 : 1;
}

int selftest() {
    // Reference values from export_models.py (Python/PyTorch); see export_check.json.
    int bad = 0;
#include "selftest_data.h"
    std::printf("selftest: %s\n", bad ? "FAILED" : "all values match the Python model");
    return bad ? 1 : 0;
}

void menu() {
    std::printf("==============================================================\n"
                " TIME EXPLORER - models learned by self-teaching neural networks\n"
                " Version %s\n"
                " EXPERIMENTAL: results are what the networks learned, not an\n"
                " authoritative account of time. Check established science.\n"
                "==============================================================\n", TE_VERSION);
    for (;;) {
        std::printf("\n 1  Age of the Universe without a cosmological model\n"
                    " 2  Look up a redshift (distances, light-travel time, H(z))\n"
                    " 3  Save a table of the learned expansion history (CSV)\n"
                    " 4  Clock rate: how fast does a clock in orbit run?\n"
                    " 5  Orbital period (Kepler's law from real orbits)\n"
                    " 6  Black-hole and quantum time-scales, Planck-time invariants\n"
                    " 7  Arrow of time: which way is the movie running?\n"
                    " 0  Quit\n> ");
        std::string c;
        if (!(std::cin >> c) || c == "0" || c == "q") break;
        if (c == "1") cosmo_summary(pick_variant());
        else if (c == "2") { int v = pick_variant(); double z; std::printf("Redshift z (e.g. 14.32 for JADES-GS-z14-0): ");
                             if (std::cin >> z) { if (z >= 0) cosmo_z(z, v); else std::printf("  Redshift must be 0 or more.\n"); } }
        else if (c == "3") { int v = pick_variant(); std::string p; std::printf("File name [expansion.csv]: "); std::cin >> p;
                             cosmo_csv(p.c_str(), v); }
        else if (c == "4") clock_rate();
        else if (c == "5") kepler();
        else if (c == "6") black_hole();
        else if (c == "7") arrow();
        if (!std::cin) { std::cin.clear(); std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); }
    }
}

}  // namespace

int main(int argc, char** argv) {
    auto var = [&](int i) { return (argc > i) ? std::max(0, std::min(NVAR - 1, std::atoi(argv[i]) - 1)) : 1; };
    if (argc >= 2 && !std::strcmp(argv[1], "age")) { cosmo_summary(var(2)); return 0; }
    if (argc >= 3 && !std::strcmp(argv[1], "z")) {
        double z = std::atof(argv[2]);
        if (z < 0) { std::printf("Redshift must be 0 or more.\n"); return 1; }
        cosmo_z(z, var(3)); return 0; }
    if (argc >= 3 && !std::strcmp(argv[1], "csv")) { cosmo_csv(argv[2], var(3)); return 0; }
    if (argc >= 2 && !std::strcmp(argv[1], "selftest")) return selftest();
    if (argc >= 2 && (!std::strcmp(argv[1], "version") || !std::strcmp(argv[1], "--version"))) {
        std::printf("Time Explorer %s\n", TE_VERSION); return 0; }
    if (argc >= 2) { std::printf("Usage: TimeExplorerCLI.exe [age [v] | z <z> [v] | csv <file> [v] | selftest | version]\n"); return 1; }
    menu();
    return 0;
}
