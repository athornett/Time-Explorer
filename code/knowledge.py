"""
Validated knowledge base about TIME.

Three layers:
  1. CONSTANTS  - CODATA 2018 / IAU / SI-defined values.
  2. FACTS      - curated, sourced statements about time, each tagged with an
                  epistemic status so the learner knows how much to trust it.
  3. LAWS       - quantitative laws the network actually learns from. Each law
                  has an "oracle" (a simulator standing in for experiment, built
                  from the validated law) and/or REAL measured data, plus real
                  "anchor" measurements used only for validation, never training.

Status tags:
  defined          - true by SI definition
  measured         - direct experimental measurement
  theory-tested    - theory confirmed by experiment to stated precision
  theory-untested  - mainstream theory with no direct experimental confirmation
  empirical        - statistical regularity with real scatter, no first-principles law
"""
import numpy as np

# ----------------------------------------------------------------------------
# 1. CONSTANTS  (SI units)
# ----------------------------------------------------------------------------
C = 299_792_458.0                 # m/s, exact (SI definition)
G = 6.67430e-11                   # m^3 kg^-1 s^-2, CODATA 2018 (rel. unc. 2.2e-5)
HBAR = 1.054571817e-34            # J s, exact (SI 2019: h fixed)
KB = 1.380649e-23                 # J/K, exact (SI 2019)
CS_HZ = 9_192_631_770             # Hz, Cs-133 hyperfine, defines the second
GM_SUN = 1.32712440018e20         # m^3/s^2, IAU
GM_EARTH = 3.986004418e14         # m^3/s^2, WGS84 / IERS
GM_JUPITER = 1.26686534e17        # m^3/s^2, JPL
GM_SATURN = 3.7931187e16          # m^3/s^2, JPL
GM_MOON = 4.9028e12               # m^3/s^2, JPL
R_EARTH_EQ = 6_378_137.0          # m, WGS84
OMEGA_EARTH = 7.2921150e-5        # rad/s, IERS
AU = 1.495978707e11               # m, exact (IAU 2012)
DAY = 86400.0
YEAR = 365.25 * DAY               # Julian year
GYR = 1e9 * YEAR
MPC = 3.0856775814913673e22       # m
T_PLANCK = np.sqrt(HBAR * G / C**5)   # 5.391e-44 s (derived combination)
TAU_MUON = 2.1969811e-6           # s, muon rest-frame lifetime (PDG)

DIM = {  # dimension vectors [M, L, T]
    "G": np.array([-1, 3, -2]), "c": np.array([0, 1, -1]),
    "hbar": np.array([1, 2, -1]),
}

# ----------------------------------------------------------------------------
# 2. FACTS
# ----------------------------------------------------------------------------
FACTS = [
    dict(id="SI-second", status="defined",
         text="The second is defined by fixing the Cs-133 ground-state hyperfine frequency at exactly 9,192,631,770 Hz.",
         source="BIPM, SI Brochure 9th ed. (2019)"),
    dict(id="clock-precision", status="measured",
         text="Optical lattice clocks reach fractional uncertainties near 1e-18, i.e. they would drift < 1 s over the age of the Universe.",
         source="Bothwell et al., Metrologia 56, 065004 (2019); McGrew et al., Nature 564, 87 (2018)"),
    dict(id="SR-muon", status="theory-tested",
         text="Muons circulating at gamma = 29.33 in the CERN storage ring lived 64.419 +/- 0.058 us versus 2.197 us at rest, as special relativity predicts.",
         source="Bailey et al., Nature 268, 301 (1977)"),
    dict(id="SR-ions", status="theory-tested",
         text="Time dilation (Ives-Stilwell test) confirmed to 2e-9 with Li+ ions at 0.34c.",
         source="Botermann et al., PRL 113, 120405 (2014)"),
    dict(id="hafele-keating", status="theory-tested",
         text="Caesium clocks flown around the world lost 59 +/- 10 ns eastward and gained 273 +/- 7 ns westward, matching combined special + general relativity predictions (-40 +/- 23, +275 +/- 21 ns).",
         source="Hafele & Keating, Science 177, 166-170 (1972)"),
    dict(id="pound-rebka", status="theory-tested",
         text="Gravitational redshift over 22.5 m height measured, agreeing with GR to 1%.",
         source="Pound & Rebka, PRL 4, 337 (1960); Pound & Snider (1964)"),
    dict(id="gravity-probe-a", status="theory-tested",
         text="A hydrogen maser rocketed to 10,000 km confirmed gravitational time dilation to 1.4e-4.",
         source="Vessot et al., PRL 45, 2081 (1980)"),
    dict(id="galileo-redshift", status="theory-tested",
         text="Eccentric-orbit Galileo satellites confirmed gravitational redshift to 2.5e-5.",
         source="Delva et al., PRL 121, 231101 (2018); Herrmann et al., PRL 121, 231102 (2018)"),
    dict(id="chou-33cm", status="theory-tested",
         text="Al+ optical clocks detected time running faster after raising one by 33 cm: (4.1 +/- 1.6)e-17 fractional.",
         source="Chou et al., Science 329, 1630 (2010)"),
    dict(id="mm-redshift", status="theory-tested",
         text="Gravitational redshift resolved across a single millimetre-scale atomic sample.",
         source="Bothwell et al., Nature 602, 420 (2022)"),
    dict(id="GPS", status="theory-tested",
         text="GPS satellite clocks run fast by ~38.6 us/day relative to ground (+45.7 gravitational, -7.1 velocity); satellite oscillators are set to 10.22999999543 MHz to compensate.",
         source="Ashby, Living Rev. Relativ. 6, 1 (2003)"),
    dict(id="shapiro-delay", status="theory-tested",
         text="Radio signals passing the Sun are delayed (Shapiro delay); Cassini confirmed GR's gamma = 1 to 2.3e-5.",
         source="Bertotti, Iess & Tortora, Nature 425, 374 (2003)"),
    dict(id="GW-speed", status="measured",
         text="Gravitational waves and light from GW170817 arrived within 1.7 s after 130 million years: their speeds agree to ~1e-15.",
         source="LIGO/Virgo/Fermi/INTEGRAL, ApJL 848, L13 (2017)"),
    dict(id="SN-dilation", status="theory-tested",
         text="Type Ia supernova light curves are stretched by (1+z)^b with b = 0.97 +/- 0.10: cosmological time dilation.",
         source="Blondin et al., ApJ 682, 724 (2008); Goldhaber et al., ApJ 558, 359 (2001)"),
    dict(id="SN-DES", status="theory-tested",
         text="DES supernovae confirm cosmological time dilation, b = 1.003 +/- 0.005.",
         source="White et al. (DES), MNRAS 533, 3365 (2024)"),
    dict(id="quasar-dilation", status="theory-tested",
         text="Quasar variability shows (1+z) time dilation out to z ~ 4.5.",
         source="Lewis & Brewer, Nature Astronomy 7, 1265 (2023)"),
    dict(id="age-universe", status="measured",
         text="Age of the Universe (flat LCDM, Planck+BAO): 13.787 +/- 0.020 Gyr, with H0 = 67.66 km/s/Mpc, Omega_m = 0.3111.",
         source="Planck Collaboration, A&A 641, A6 (2020)"),
    dict(id="second-law", status="theory-tested",
         text="Entropy of an isolated macroscopic system does not decrease; this is the only fundamental-looking source of a thermodynamic arrow of time.",
         source="Classical thermodynamics; statistical foundations by Boltzmann"),
    dict(id="fluctuation-theorem", status="theory-tested",
         text="Small systems briefly violate the second law with probability ratio P(-S)/P(+S) = exp(-S/k); observed with optically trapped beads.",
         source="Evans & Searles (1994); Wang et al., PRL 89, 050601 (2002)"),
    dict(id="crooks", status="theory-tested",
         text="Crooks relation P_F(W)/P_R(-W) = exp((W - dF)/kT), confirmed by RNA-unfolding experiments.",
         source="Crooks, PRE 60, 2721 (1999); Collin et al., Nature 437, 231 (2005)"),
    dict(id="arrow-guess", status="theory-tested",
         text="The optimal probability of correctly guessing a movie's time direction is 1/(1+exp(-W_diss/kT)).",
         source="Feng & Crooks, PRL 101, 090602 (2008); Seif, Hafezi & Jarzynski, Nature Physics 17, 105 (2021)"),
    dict(id="landauer", status="theory-tested",
         text="Erasing one bit dissipates at least kT ln 2 of heat; confirmed experimentally.",
         source="Landauer (1961); Berut et al., Nature 483, 187 (2012)"),
    dict(id="T-violation", status="measured",
         text="Fundamental physics is not perfectly time-symmetric: direct T violation observed in neutral kaons and B mesons.",
         source="CPLEAR, PLB 444, 43 (1998); BaBar, PRL 109, 211801 (2012)"),
    dict(id="CPT", status="theory-tested",
         text="CPT symmetry holds to all tested precision (e.g. antiproton/proton charge-to-mass ratio to 16 ppt).",
         source="BASE Collaboration, Nature 601, 53 (2022)"),
    dict(id="exp-decay", status="theory-tested",
         text="Radioactive decay is exponential with fixed half-lives over enormous ranges; tiny deviations at very long times have been observed in other quantum decays.",
         source="Rothe, Hintschich & Monkman, PRL 96, 163601 (2006)"),
    dict(id="zeno", status="measured",
         text="Frequent measurement slows quantum evolution (quantum Zeno effect).",
         source="Itano et al., PRA 41, 2295 (1990)"),
    dict(id="QSL", status="theory-tested",
         text="Quantum speed limits: a state needs at least max(pi hbar/(2 dE), pi hbar/(2 <E>)) to become orthogonal (Mandelstam-Tamm, Margolus-Levitin); observed with trapped atoms.",
         source="Mandelstam & Tamm (1945); Margolus & Levitin, Physica D 120, 188 (1998); Ness et al., Science Advances 7, eabj9119 (2021)"),
    dict(id="time-crystals", status="measured",
         text="Discrete time crystals - systems spontaneously breaking time-translation symmetry - observed in trapped ions and NV centres, and on a quantum processor.",
         source="Zhang et al., Nature 543, 217 (2017); Choi et al., Nature 543, 221 (2017); Mi et al., Nature 601, 531 (2022)"),
    dict(id="attosecond", status="measured",
         text="Shortest controlled light pulses ~43 as; electron dynamics observable on attosecond scales (2023 Nobel Prize).",
         source="Gaumnitz et al., Optics Express 25, 27506 (2017)"),
    dict(id="zeptosecond", status="measured",
         text="Photon crossing an H2 molecule takes ~247 zeptoseconds.",
         source="Grundmann et al., Science 370, 339 (2020)"),
    dict(id="hawking", status="theory-untested",
         text="Black holes should radiate (Hawking radiation); evaporation time 5120 pi G^2 M^3 / (hbar c^4). Not yet observed; analogue (sonic) horizons show the effect.",
         source="Hawking, Nature 248, 30 (1974); Steinhauer, Nature Physics 12, 959 (2016) [analogue]"),
    dict(id="planck-time", status="theory-untested",
         text="Planck time sqrt(hbar G/c^5) = 5.39e-44 s is the scale where quantum gravity is expected to matter; no experiment probes it.",
         source="Planck (1899); dimensional analysis"),
    dict(id="circadian", status="measured",
         text="The human intrinsic circadian period is 24.18 h on average.",
         source="Czeisler et al., Science 284, 2177 (1999)"),
    dict(id="allometry", status="empirical",
         text="Animal heart rate scales roughly as M^-1/4 (f ~ 241 M^-0.25 bpm, M in kg).",
         source="Stahl, J. Appl. Physiol. 22, 453 (1967); West, Brown & Enquist, Science 276, 122 (1997)"),
    dict(id="time-perception", status="empirical",
         text="Interval timing in humans and animals follows scalar timing: the error grows in proportion to the interval (Weber's law for time).",
         source="Gibbon, Psychological Review 84, 279 (1977)"),
    dict(id="earth-rotation", status="measured",
         text="Tidal friction lengthens Earth's day by ~1.8 ms per century (from ancient eclipse records).",
         source="Stephenson, Morrison & Hohenkerk, Proc. R. Soc. A 472, 20160404 (2016)"),
]

# ----------------------------------------------------------------------------
# 3. LAWS - learnable modules
# ----------------------------------------------------------------------------
rng_global = np.random.default_rng(0)


def _noisy(y, rel, rng):
    return y * (1 + rel * rng.standard_normal(np.shape(y)))


# ---- Oracles: simulate an "experiment" built from a validated law ----------

def oracle_schwarzschild_dilation(X, rng, rel=2e-5):
    """X[:,0]=beta (tangential v/c), X[:,1]=phi=GM/(r c^2). Exact Schwarzschild
    clock rate dtau/dt for tangential motion. Tested by GPS, GP-A, Galileo, muons."""
    beta, phi = X[:, 0], X[:, 1]
    y = np.sqrt(1 - 2 * phi - beta**2)
    return _noisy(y, rel, rng)


def oracle_decay(X, rng):
    """X[:,0]=t/T_half. Monte-Carlo of N=200,000 nuclei, surviving fraction."""
    N = 200_000
    p = 2.0 ** (-X[:, 0])
    return rng.binomial(N, p) / N


def oracle_free_fall(X, rng, rel=1e-3):
    """X: M [kg], r [m] of a uniform pressureless sphere -> collapse time."""
    M, r = X[:, 0], X[:, 1]
    rho = 3 * M / (4 * np.pi * r**3)
    return _noisy(np.sqrt(3 * np.pi / (32 * G * rho)), rel, rng)


def oracle_light_time(X, rng, rel=1e-4):
    """Light travel time over distance r (lunar laser ranging, radar)."""
    return _noisy(X[:, 0] / C, rel, rng)


def oracle_schwarzschild_time(X, rng, rel=1e-4):
    """Horizon light-crossing time r_s/c = 2GM/c^3 (GR; confirmed via
    LIGO ringdowns and EHT shadow sizes at the ~10% level)."""
    return _noisy(2 * G * X[:, 0] / C**3, rel, rng)


def oracle_hawking(X, rng, rel=1e-4):
    """Hawking evaporation time (THEORY - UNTESTED)."""
    M = X[:, 0]
    return _noisy(5120 * np.pi * G**2 * M**3 / (HBAR * C**4), rel, rng)


def oracle_qsl(X, rng, rel=0.0):
    """Quantum speed limit measured by *simulating* Schroedinger evolution.
    X[:,0] = energy splitting Delta (J). Equal superposition of two levels;
    we numerically find the first time |<psi(0)|psi(t)>| hits 0."""
    D = X[:, 0]
    out = np.empty_like(D)
    for i, d in enumerate(D):
        w = d / HBAR
        t = np.linspace(0, 1.2 * np.pi / w, 4001)
        overlap = np.abs(0.5 * (1 + np.exp(-1j * w * t))) ** 2  # fidelity (smooth at its zero)
        j = np.argmin(overlap)
        # refine with parabola around minimum
        if 0 < j < len(t) - 1:
            y0, y1, y2 = overlap[j - 1], overlap[j], overlap[j + 1]
            den = (y0 - 2 * y1 + y2)
            shift = 0.5 * (y0 - y2) / den if den != 0 else 0.0
            out[i] = t[j] + shift * (t[1] - t[0])
        else:
            out[i] = t[j]
    return out  # = pi*hbar/Delta, with mean energy <E> = Delta/2 -> pi hbar/(2<E>)


def oracle_cosmic_age(X, rng, rel=1e-4):
    """Flat LCDM with radiation: t0 = integral_0^1 da / (a H(a)).
    X[:,0]=H0 [km/s/Mpc], X[:,1]=Omega_m."""
    H0, Om = X[:, 0], X[:, 1]
    Or = 9.1e-5
    a = np.linspace(1e-8, 1, 20001)[None, :]
    E = np.sqrt(Or / a**4 + Om[:, None] / a**3 + (1 - Om[:, None] - Or))
    integrand = 1.0 / (a * E)
    t_over_H = np.trapezoid(integrand, a, axis=1)
    H0_si = H0 * 1e3 / MPC
    return _noisy(t_over_H / H0_si / GYR, rel, rng)


def oracle_sn_stretch(X, rng, rel=0.04):
    """Observed light-curve width / rest-frame width, z in X[:,0] as (1+z).
    Real SNe have ~4% intrinsic stretch scatter."""
    return _noisy(X[:, 0] ** 1.0, rel, rng)


# ---- Real measured data ----------------------------------------------------

# Orbits: semi-major axis (m), GM of central body, period (s), GM of orbiter.
# Planet values: JPL / NASA fact sheets (MEAN semi-major axes). Satellites: JPL.
# v1 used osculating J2000 axes for Saturn (9.5826) and Uranus (19.2184); the
# anomaly stage flagged both as -0.7% / -0.27% outliers, so they were corrected.
REAL_ORBITS = [
    # name,      a [m],             GM_central, period [s],         GM_orbiter
    ("Mercury",  0.387098 * AU,      GM_SUN,  87.9691 * DAY,       2.2032e13),
    ("Venus",    0.723332 * AU,      GM_SUN,  224.701 * DAY,       3.24859e14),
    ("Earth",    1.000001018 * AU,   GM_SUN,  365.256363 * DAY,    GM_EARTH + GM_MOON),
    ("Mars",     1.523679 * AU,      GM_SUN,  686.980 * DAY,       4.282837e13),
    ("Ceres",    2.7691 * AU,        GM_SUN,  1680.5 * DAY,        6.26e10),
    ("Jupiter",  5.2044 * AU,        GM_SUN,  4332.59 * DAY,       GM_JUPITER),
    ("Saturn",   9.5371 * AU,        GM_SUN,  10759.22 * DAY,      GM_SATURN),
    ("Uranus",   19.1913 * AU,       GM_SUN,  30688.5 * DAY,       5.793939e15),
    ("Neptune",  30.07 * AU,         GM_SUN,  60195.0 * DAY,       6.836529e15),
    ("Moon",     384_399e3,          GM_EARTH, 27.321661 * DAY,    GM_MOON),
    ("GPS sat",  26_561.75e3,        GM_EARTH, 43_082.0,           0.0),
    ("Geostat.", 42_164.0e3,         GM_EARTH, 86_164.09,          0.0),
    ("Io",       421_700e3,          GM_JUPITER, 1.769137786 * DAY, 5.959916e12),
    ("Europa",   671_034e3,          GM_JUPITER, 3.551181 * DAY,    3.202739e12),
    ("Ganymede", 1_070_412e3,        GM_JUPITER, 7.15455296 * DAY,  9.887834e12),
    ("Callisto", 1_882_709e3,        GM_JUPITER, 16.6890184 * DAY,  7.179289e12),
    ("Titan",    1_221_870e3,        GM_SATURN, 15.945 * DAY,       8.978138e12),
]

# Resting heart rate (bpm) vs body mass (kg): approximate textbook values.
# Empirical with large scatter - included to contrast "law" vs "regularity".
REAL_HEART = [
    ("Mouse", 0.025, 600), ("Hamster", 0.1, 450), ("Rat", 0.3, 350),
    ("Guinea pig", 0.9, 250), ("Rabbit", 2.0, 205), ("Cat", 3.5, 150),
    ("Dog (medium)", 20.0, 90), ("Sheep", 60.0, 75), ("Human", 70.0, 70),
    ("Pig", 150.0, 70), ("Horse", 500.0, 38), ("Cow", 600.0, 55),
    ("Elephant", 4000.0, 30),
]

# ---- Anchors: real measurements used ONLY to validate learned rules ---------
ANCHORS = {
    "gps_daily_gain_us": dict(value=38.6, unc=0.1, source="Ashby 2003"),
    "gps_factory_freq_MHz": dict(value=10.22999999543, unc=1e-11, source="GPS ICD / Ashby 2003"),
    "chou_33cm_frac": dict(value=4.1e-17, unc=1.6e-17, source="Chou et al. 2010"),
    "muon_lifetime_us": dict(gamma=29.327, value=64.419, unc=0.058, source="Bailey et al. 1977"),
    "age_universe_Gyr": dict(H0=67.66, Om=0.3111, value=13.787, unc=0.020, source="Planck 2018"),
    "sn_stretch_exponent": dict(value=1.003, unc=0.005, source="DES, White et al. 2024"),
    "half_life_C14_yr": dict(value=5700, unc=30, source="NNDC (Kutschera 2013 recommended)"),
}
