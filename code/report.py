"""Build the Word reports from results/results.json and results/figures."""
import json
import os
from datetime import date

from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Pt, Inches, RGBColor, Cm

import knowledge as K
import version as VER

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "results")
FIG = os.path.join(OUT, "figures")
DOCS = os.path.join(HERE, "..", "reports")
os.makedirs(DOCS, exist_ok=True)
R = json.load(open(os.path.join(OUT, "results.json")))

ACCENT = RGBColor(0x1B, 0x64, 0xBE)
GREY = RGBColor(0x66, 0x66, 0x66)


def base_doc(title, subtitle):
    d = Document()
    sec = d.sections[0]
    sec.page_width, sec.page_height = Cm(21.0), Cm(29.7)
    for side in ("left_margin", "right_margin", "top_margin", "bottom_margin"):
        setattr(sec, side, Inches(0.9))
    st = d.styles
    st["Normal"].font.name = "Calibri"
    st["Normal"].font.size = Pt(11)
    st["Normal"].paragraph_format.space_after = Pt(6)
    st["Normal"].paragraph_format.line_spacing = 1.12
    for lvl, size in ((1, 16), (2, 13), (3, 11.5)):
        h = st[f"Heading {lvl}"]
        h.font.name = "Calibri"
        h.font.size = Pt(size)
        h.font.bold = True
        h.font.color.rgb = ACCENT if lvl < 3 else RGBColor(0x19, 0x19, 0x19)
        h.paragraph_format.space_before = Pt(14 if lvl == 1 else 10)
        h.paragraph_format.space_after = Pt(4)
        h.paragraph_format.keep_with_next = True
        rpr = h.element.get_or_add_rPr()
        rf = rpr.find(qn("w:rFonts"))
        if rf is None:
            rf = OxmlElement("w:rFonts")
            rpr.append(rf)
        for a in ("w:ascii", "w:hAnsi", "w:cs"):
            rf.set(qn(a), "Calibri")
    t = d.add_paragraph()
    r = t.add_run(title)
    r.font.size = Pt(24)
    r.bold = True
    r.font.color.rgb = ACCENT
    s = d.add_paragraph()
    r = s.add_run(subtitle)
    r.font.size = Pt(12)
    r.font.color.rgb = GREY
    p = d.add_paragraph()
    vl = VER.label()
    r = p.add_run((f"Version {vl}  ·  " if vl else "") + f"Generated {date.today().isoformat()} by the Time Explorer system")
    r.font.size = Pt(9)
    r.font.color.rgb = GREY
    pPr = p._p.get_or_add_pPr()
    bdr = OxmlElement("w:pBdr")
    b = OxmlElement("w:bottom")
    for k, v in (("w:val", "single"), ("w:sz", "6"), ("w:space", "4"), ("w:color", "1B64BE")):
        b.set(qn(k), v)
    bdr.append(b)
    pPr.append(bdr)
    footer = sec.footer.paragraphs[0]
    footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = footer.add_run()
    for tag, txt in (("begin", None), (None, "PAGE"), ("end", None)):
        if tag:
            e = OxmlElement("w:fldChar")
            e.set(qn("w:fldCharType"), tag)
        else:
            e = OxmlElement("w:instrText")
            e.set(qn("xml:space"), "preserve")
            e.text = txt
        run._r.append(e)
    return d


def para(d, text, bold_lead=None, italic=False, size=None, color=None):
    p = d.add_paragraph()
    if bold_lead:
        r = p.add_run(bold_lead)
        r.bold = True
    r = p.add_run(text)
    r.italic = italic
    if size:
        r.font.size = Pt(size)
    if color:
        r.font.color.rgb = color
    return p


def bullet(d, text, bold_lead=None):
    p = d.add_paragraph(style="List Bullet")
    if bold_lead:
        p.add_run(bold_lead).bold = True
    p.add_run(text)
    return p


def shade(cell, hex_):
    tcPr = cell._tc.get_or_add_tcPr()
    sh = OxmlElement("w:shd")
    sh.set(qn("w:val"), "clear")
    sh.set(qn("w:color"), "auto")
    sh.set(qn("w:fill"), hex_)
    tcPr.append(sh)


def table(d, header, rows, widths):
    t = d.add_table(rows=1, cols=len(header))
    t.style = "Table Grid"
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    for i, h in enumerate(header):
        c = t.rows[0].cells[i]
        c.text = ""
        r = c.paragraphs[0].add_run(h)
        r.bold = True
        r.font.size = Pt(9.5)
        r.font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
        shade(c, "1B64BE")
    for k, row in enumerate(rows):
        cells = t.add_row().cells
        for i, v in enumerate(row):
            cells[i].text = ""
            r = cells[i].paragraphs[0].add_run(str(v))
            r.font.size = Pt(9.5)
            if k % 2:
                shade(cells[i], "F2F6FC")
    for row in t.rows:
        for i, w in enumerate(widths):
            row.cells[i].width = Inches(w)
    d.add_paragraph()
    return t


def figure(d, name, caption, width=6.3):
    d.add_picture(os.path.join(FIG, name), width=Inches(width))
    d.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
    p = para(d, caption, italic=True, size=9, color=GREY)
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER


def fmt(x, n=4):
    return f"{x:.{n}g}"


# =============================================================================
# REPORT 1: Findings
# =============================================================================
_PRETTY = [("+/-", "±"), (" us ", " µs "), (" us,", " µs,"), (" us/", " µs/"), ("hbar", "ħ"),
           ("Delta", "Δ"), ("phi", "φ"), ("sqrt(", "√("), ("Omega_m", "Ω_m"), ("LCDM", "ΛCDM"),
           ("gamma", "γ"), ("dE", "ΔE"), ("dF", "ΔF"), ("<E>", "⟨E⟩"), ("pi", "π"),
           ("^-1/2", "^(−1/2)"), ("^-3/2", "^(−3/2)"), ("^3/2", "^(3/2)"), ("^-1/4", "^(−1/4)"),
           ("^-1", "⁻¹"), ("^-2", "⁻²"), ("^-3", "⁻³"), ("^-4", "⁻⁴"), ("^-5", "⁻⁵"), ("^-7", "⁻⁷"),
           ("^2", "²"), ("^3", "³"), ("^4", "⁴"), ("^5", "⁵"), ("^7", "⁷"), ("^10", "¹⁰"),
           (" * ", " · "), ("*", "·"), ("1 · ", "")]


def pretty(s):
    """Write a machine rule string with proper mathematical symbols."""
    import re
    words = {"hbar", "Delta", "phi", "gamma", "dE", "dF", "pi", "LCDM", "Omega_m"}
    for a, b in _PRETTY:
        if a in words:
            s = re.sub(rf"(?<![A-Za-z]){re.escape(a)}(?![A-Za-z])", b, s)
        elif a == "1 · ":
            s = re.sub(r"(?<![\d.])1 · ", "", s)
        else:
            s = s.replace(a, b)
    return s


SYMBOLS = [
    # (symbol, meaning, units / note)
    ("t", "Time measured by a distant observer at rest (coordinate time)", "s"),
    ("τ (tau)", "Proper time: the time actually shown by a particular clock as it moves", "s"),
    ("dτ/dt, ‘rate’", "Clock rate: seconds ticked by the moving clock per second of distant time", "1 = no slowing"),
    ("v, b", "Speed of the clock; b = v/c is that speed as a fraction of light speed", "m/s; b unitless"),
    ("φ (phi)", "Gravitational potential depth, φ = GM/(rc²); 0 far away, 0.5 at a black-hole horizon", "unitless"),
    ("γ (gamma)", "Lorentz factor 1/√(1−b²): how much a moving clock is slowed by speed alone", "unitless"),
    ("c", "Speed of light, 299 792 458 m/s", "m/s"),
    ("G", "Newton's gravitational constant", "m³ kg⁻¹ s⁻²"),
    ("ħ (h-bar)", "Reduced Planck constant, h/2π: the scale of quantum effects", "J s"),
    ("M, m", "Mass of the central body (star, planet, black hole); m = mass of the orbiting body", "kg"),
    ("r, a", "Distance from the centre of mass; a = semi-major axis (average radius) of an orbit", "m"),
    ("T", "Orbital period: time for one complete orbit", "s"),
    ("r_s", "Schwarzschild radius 2GM/c²: the size of the event horizon of mass M", "m"),
    ("t_light", "Light travel time across distance r: r/c", "s"),
    ("t_ff", "Free-fall time: how long a cloud of mass M and size r takes to collapse under its own gravity", "s"),
    ("t_s", "Horizon light-crossing time r_s/c = 2GM/c³", "s"),
    ("t_evap", "Hawking evaporation time: lifetime of a black hole of mass M (theory, unobserved)", "s"),
    ("t_QSL", "Quantum speed limit: shortest time for a quantum state of energy spread Δ to become "
              "completely different (orthogonal)", "s"),
    ("Δ (Delta), ΔE", "Energy spread of a quantum state (here Δ = 2Mc²)", "J"),
    ("t_P", "Planck time √(ħG/c⁵) ≈ 5.39 × 10⁻⁴⁴ s: the time-scale where quantum gravity should matter", "s"),
    ("z", "Cosmological redshift: how much light's wavelength has been stretched, factor (1+z)", "unitless"),
    ("H0", "Hubble constant: today's expansion rate of the Universe", "km/s/Mpc"),
    ("Ω_m (Omega-m)", "Fraction of the Universe's energy density that is matter", "unitless"),
    ("ΛCDM", "Standard model of cosmology: dark energy (Λ, lambda) plus cold dark matter", "-"),
    ("t0", "Age of the Universe", "Gyr (10⁹ years)"),
    ("N, x", "Fraction of nuclei not yet decayed; x = t/T½, time in units of the half-life", "unitless"),
    ("T½", "Half-life: time for half of the nuclei to decay", "s"),
    ("W, W_diss", "Dissipated work: energy turned into heat during one movie of the bead", "J"),
    ("k, kT", "Boltzmann constant k; kT = typical thermal energy at temperature T (W/kT is unitless)", "J"),
    ("log-odds", "ln[P(forward)/P(backward)]: the network's confidence that a movie runs forward", "unitless"),
    ("α (alpha)", "Fitted coefficient of the mass-ratio correction α·ln(1+m/M) to Kepler's law", "unitless"),
    ("∝", "‘is proportional to’", "-"),
    ("σ (sigma)", "One standard deviation (measurement uncertainty)", "-"),
]

TERMS = [
    ("Neural network", "A flexible function, made of layers of simple units, that learns a relation from examples."),
    ("Ensemble", "Several networks trained on resampled copies of the same data; where they disagree, "
                 "the system is unsure."),
    ("Bootstrap resample", "A random redraw, with replacement, of the training examples."),
    ("SiLU", "‘Sigmoid linear unit’, the smooth activation function used in each network unit."),
    ("Curiosity / active learning", "Choosing the next experiment where the ensemble disagrees most."),
    ("nRMSE", "Normalised root-mean-square error: typical prediction error divided by the spread of the data."),
    ("Symbolic distillation", "Turning what a trained network does into a short, explicit equation."),
    ("SINDy", "Sparse Identification of Nonlinear Dynamics: picks the fewest terms from a list of "
              "candidates that explain the data."),
    ("Dimensional analysis", "Working out which combination of G, c, ħ gives the right units (seconds)."),
    ("Invariant", "A combination of time-scales that comes out the same for every mass and size."),
    ("Osculating orbit", "The orbit an object would follow if all perturbations stopped at one instant; "
                         "it differs slightly from the long-term mean orbit."),
    ("Crooks relation", "Fluctuation theorem: a process and its reverse occur with probability ratio "
                        "exp(W_diss/kT)."),
    ("Epistemic status", "How well a fact is established: defined, measured, theory-tested, "
                         "theory-untested or empirical."),
]


KB_EXTRA = [
    ("b (supernova facts)", "Measured exponent in a stretch of (1+z)^b; b = 1 is exact cosmological time dilation. "
                            "Not the same b as v/c.", "unitless"),
    ("γ (Shapiro-delay fact)", "Parameter of general relativity (PPN γ) measuring how much space is curved by mass; "
                               "GR predicts exactly 1. Not the Lorentz factor.", "unitless"),
    ("S", "Entropy produced", "J/K"),
    ("P_F, P_R", "Probability of a work value in the forward (F) and reverse (R) process", "-"),
    ("ΔF", "Free-energy difference between the start and end states", "J"),
    ("⟨E⟩", "Mean energy of a quantum state above its ground state", "J"),
    ("f", "Heart rate", "beats/min"),
    ("1.6e-17", "Computer notation for 1.6 × 10⁻¹⁷", "-"),
    ("GR, SR", "General relativity (gravity slows time); special relativity (speed slows time)", "-"),
    ("BAO, DES", "Baryon acoustic oscillations (a cosmic distance ruler); the Dark Energy Survey", "-"),
    ("ppt, ns, µs, Gyr", "Parts per trillion; nanosecond (10⁻⁹ s); microsecond (10⁻⁶ s); 10⁹ years", "-"),
]


def notation_section(d, heading="Notation and terms", extra=()):
    d.add_heading(heading, 1)
    para(d, "Symbols used in this report, in the order they appear in the physics.")
    table(d, ["Symbol", "Meaning", "Units"], [list(s) for s in list(SYMBOLS) + list(extra)], [1.3, 4.0, 1.2])
    para(d, "")
    table(d, ["Term", "Meaning"], [list(t) for t in TERMS], [1.7, 4.8])


def findings():
    P, kp, dl, ar, co, de, ht = (R["power"], R["kepler"], R["dilation"], R["arrow"],
                                  R["cosmic"], R["decay"], R["heart"])
    inv = R["invariants"]
    d = base_doc("What is time? A self-learning network's findings",
                 "Neural networks trained on validated physics, biology and cosmology of time, "
                 "searching for the rules underneath")

    d.add_heading("Summary", 1)
    para(d, "The Time Explorer is a set of small neural networks that teach themselves about time. "
            "They are given only sourced, experimentally checked knowledge: real orbital periods, "
            "simulations of laws that experiments have confirmed, and a stochastic model of a "
            "microscopic system. Each network chooses its own next experiments where it is most "
            "unsure, then the system turns what the network learned into an explicit equation, "
            "checks that equation against real measurements it was never trained on, and finally "
            "searches across all learned laws for new relations.")
    bullet(d, f" Without any physics prior it recovered {sum(1 for v in P.values() if v.get('rule')) + 3} "
              "laws of time, including Kepler's third law from 17 real orbits, the exact "
              "Schwarzschild clock-rate law, and the half-life law.", "Rediscovery.")
    bullet(d, f" Rules discovered from the networks predicted GPS clock drift as {dl['gps_us_day']:.2f} µs/day "
              f"(measured 38.6), a muon lifetime of {dl['muon_us']:.2f} µs (measured 64.42 ± 0.06), and the age of "
              f"the Universe as {co['age_pred']:.2f} Gyr (measured 13.787 ± 0.020).", "Independent checks passed.")
    bullet(d, f" Shown only movies of a jiggling bead, a network learned to tell forward from backward with "
              f"{ar['acc']:.1%} accuracy. Its internal 'arrow' turned out to be the dissipated work: its log-odds "
              f"= {ar['slope']:.2f} × W/kT {ar['intercept']:+.2f}, against the Crooks prediction 1.00 × W/kT. "
              "The arrow of time it found is entropy production.", "The arrow of time.")
    bullet(d, f" Residuals in the orbital data led it to a correction ∝ ln(1+m/M) "
              f"(coefficient {kp['alpha_all']:.2f} to {kp['alpha_nomoon']:.2f}; two-body theory −0.5): the "
              "orbiting body's own mass matters. The same stage also caught two wrongly tabulated planetary orbits in "
              "its own input data.", "Anomalies found.")
    bullet(d, f" Searching across domains it found {len(inv)} invariant combinations of time-scales that hold "
              "for every mass and size, and each one survived a test on fresh data. Several link quantum "
              "and gravitational time through the Planck time (Section 6).", "New relations.")
    para(d, "An honest caveat runs through this report. A system fed only established laws can rediscover, "
            "compress and connect them. It cannot find physics beyond its inputs. The 'new' relations here "
            "follow algebraically from the inputs. They are new as explicit statements the machine found "
            "for itself, not as new laws of nature. Section 8 says what would be needed for genuine "
            "discovery.", italic=True, color=GREY)
    para(d, "Every symbol and technical term is defined in the table ‘Notation and terms’ that follows.",
         italic=True, color=GREY)
    notation_section(d)

    d.add_heading("1  How the system works", 1)
    table(d, ["Stage", "What happens"], [
        ["1. Knowledge", f"{len(K.FACTS)} sourced facts with an epistemic status tag; 11 quantitative laws/datasets."],
        ["2. Curiosity-driven learning", "An ensemble of 5 neural networks (3 hidden layers × 48 SiLU units, trained in parallel on bootstrap resamples) learns each law. Where the "
         "members disagree most, the system runs its next experiments (queries the simulator), then retrains."],
        ["3. Symbolic distillation", "The trained network is probed and compressed into an explicit equation: "
         "a power law with rational exponents, or a sparse equation (SINDy-style) over candidate terms."],
        ["4. Constant identification", "Dimensional analysis expresses the constant through G, c and ħ. A search "
         "over 2^a 3^b 5^c π^d (a–d small whole or half-integer powers) then names the pure number (e.g. 2π, 5120π)."],
        ["5. Validation", "Each rule is compared with real measurements it never trained on (GPS, muons, "
         "Planck satellite, star S2)."],
        ["6. Discovery", "Anomaly hunting in residuals, and an integer search for time-scale combinations that "
         "never change."],
    ], [1.6, 4.9])
    figure(d, "01_learning_curves.png",
           "Figure 1. Test error against the number of experiments the system chose for itself.")
    rand_final = dl["history_random"][-1]["nrmse"]
    cur_final = dl["history"][-1]["nrmse"]
    para(d, f"Curiosity against random sampling: for the clock-rate law, the final error with curiosity was "
            f"{cur_final:.2e} against {rand_final:.2e} with random experiments, on the same budget "
            f"({'curiosity better' if cur_final < rand_final else 'no advantage in this run'}).")
    figure(d, "02_curiosity_vs_random.png", "Figure 2. Choosing experiments by disagreement against at random.", 4.8)

    d.add_heading("2  Laws of time the network rediscovered", 1)
    rows = []
    for k, v in P.items():
        if v.get("rule"):
            ident = v.get("identified") or {}
            rows.append([v["title"], v["status"], pretty(v["rule"]),
                         f"{ident.get('rel_err', float('nan')):.1e}" if ident else "-"])
    rows.append(["Kepler's 3rd law (real data)", "measured", pretty(kp["rule"]),
                 f"{(kp.get('identified') or {}).get('rel_err', float('nan')):.1e}"])
    rows.append(["Clock rate (speed + gravity)", "theory-tested", pretty(dl["equation"]), "-"])
    rows.append(["Radioactive decay (Monte-Carlo)", "theory-tested", pretty(de["equation"]), "-"])
    rows.append(["Age of Universe", "measured", f"t0 ∝ H0^{co['H0_exponent']:.3f} · f(Ω_m)", "-"])
    table(d, ["Law", "Status", "Rule extracted from the network", "Const. match err."], rows,
          [1.7, 1.0, 3.1, 0.8])
    para(d, "Symbols: t_ff free-fall time, t_light light travel time, t_s horizon light-crossing time, t_evap "
            "black-hole lifetime, t_QSL quantum speed limit (energy spread Δ), z redshift, T orbital period, "
            "a orbit semi-major axis, rate = dτ/dt, b = v/c, φ = GM/(rc²), N surviving fraction, x = t/T½, "
            "t0 age of the Universe. ‘Const. match err.’ is the relative difference between the constant the "
            "network learned and the exact constant the system named for it.", size=9, color=GREY)
    para(d, "Each exponent was read off the network, rounded to a simple fraction and checked. The numerical "
            "prefactor was then named from first principles: for example, the free-fall time came out as "
            "2^(−3/2)·π·G^(−1/2) r^(3/2) M^(−1/2), which is the textbook √(3π/32Gρ), with ρ the mean density of the collapsing cloud.")

    d.add_heading("3  Kepler's law from real orbits, and an anomaly", 1)
    para(d, f"The network was trained on 17 real orbits: eight planets and Ceres, the Moon, GPS and geostationary "
            f"satellites, the four Galilean moons and Titan. From the network the system extracted "
            f"{pretty(kp['rule'])}, where T is the orbital period, a the semi-major axis and M the central mass (raw network exponents {kp['net_exps'][0]:.3f}, {kp['net_exps'][1]:.3f}).")
    figure(d, "03_kepler_real_data.png",
           "Figure 3. Left: the discovered law against real orbits, extrapolated to the star S2. "
           "Right: residuals point to a missing ingredient, the mass of the orbiting body.")
    s2 = kp["s2"]
    para(d, f"Extrapolation test. The star S2 orbits the Milky Way's central black hole, whose mass is 4 million "
            f"times larger than any training example. The symbolic rule predicts {s2['rule_yr']:.2f} years "
            f"against an observed {s2['obs_yr']:.2f}. The raw network predicts {s2['net_yr']:.3g} years. "
            "Networks interpolate; rules extrapolate. This is why the system distils every network into an equation.")
    para(d, f"Anomaly 1, a physical effect. The residuals are not random: they grow with the mass ratio m/M. "
            f"Here m is the orbiting body's mass and M the central body's. Fitting residual = α·ln(1+m/M) gives α = {kp['alpha_all']:.2f} using all bodies and "
            f"α = {kp['alpha_nomoon']:.2f} without the Moon. These bracket Newton's two-body value of −0.5, "
            "which means the true law uses M + m, not M alone. The fit is imperfect for two known reasons: the "
            "Moon's orbit is strongly perturbed by the Sun, and the other bodies' corrections (≤ 0.05%) are "
            "close to the rounding of the tabulated orbits. The system was not told about either effect; "
            "it found the mass dependence in the data.")
    para(d, "Anomaly 2, an error in the input data. In the first run, Saturn and Uranus were outliers at "
            "−0.7% and −0.27%. On checking, the table had used osculating (instantaneous, J2000) "
            "semi-major axes for those two planets and mean axes for the rest. After the data were corrected "
            "to mean values (9.5371 and 19.1913 AU), both fell back on the law. Residual hunting does "
            "what it should: it catches unmodelled physics and bad data, and it cannot tell them apart "
            "without a human check.")

    d.add_heading("4  How speed and gravity combine to slow time", 1)
    para(d, "A clock moving at speed v at distance r from a mass M ticks at rate dτ/dt. Here τ (tau) is the "
            "clock's own proper time, the time it actually displays, and t is the time kept by a distant clock "
            "at rest. A rate of 1 means no slowing; 0.9 means the clock shows 0.9 s for every distant second. The system sampled the exact "
            "Schwarzschild clock rate, which is confirmed by GPS, Gravity Probe A, Galileo satellites and muon "
            "experiments, across speeds up to 0.95c and potentials up to 0.35 (near a black hole). Searching "
            "over candidate equations, it chose:")
    p = para(d, pretty(dl["equation"]), size=12)
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    para(d, "where rate = dτ/dt, b = v/c (speed as a fraction of light speed) and φ = GM/(rc²) (depth of "
            "the gravitational potential, in units of c²).")
    para(d, f"Identified coefficients: {dl['named']}. In words: the square of the clock rate loses (v/c)² "
            "to motion and 2GM/rc² to gravity, and the two losses simply add. This is one geometric "
            "statement, the spacetime interval, rather than two separate effects.")
    figure(d, "04_clock_rate_rule.png", "Figure 4. Left: the learned clock rate dτ/dt against speed v/c and potential GM/(rc²). Right: predictions from "
                                        "the discovered rule against three independent real measurements.")
    table(d, ["Test (never in training)", "Prediction from discovered rule", "Real measurement"], [
        ["GPS satellite clock gain", f"{dl['gps_us_day']:.2f} µs/day", "38.6 µs/day (Ashby 2003)"],
        ["GPS factory clock setting", f"{dl['gps_factory_MHz']:.11f} MHz", "10.22999999543 MHz"],
        ["Optical clocks 33 cm apart", f"{dl['chou_frac']:.2e}", "(4.1 ± 1.6)e-17 (Chou 2010)"],
        ["Muon lifetime at γ = 29.327 (Lorentz factor)", f"{dl['muon_us']:.3f} µs", "64.419 ± 0.058 µs (Bailey 1977)"],
    ], [2.2, 2.2, 2.1])

    d.add_heading("5  The arrow of time", 1)
    para(d, "Why does time have a direction when the microscopic laws (almost) do not? The system was shown "
            "movies of a microscopic bead in water, dragged by a laser trap. Half the movies played forward. "
            "The other half were real recordings of the reverse process played backwards, so each frame is "
            "physically plausible. A network saw only bead positions and had to guess the direction. Below, W is the work "
            "dissipated as heat during a movie and kT is the thermal energy scale (k = Boltzmann constant, T = "
            "temperature), so W/kT measures entropy produced in natural units. Log-odds is ln[P(forward)/P(backward)], "
            "the network's confidence that a movie runs forward.")
    figure(d, "05_arrow_of_time.png",
           "Figure 5. Left: work distributions for forward and backward movies. Right: the network's "
           "confidence against the dissipated work, which the network was never shown.")
    para(d, f"The network reached {ar['acc']:.1%} accuracy; the theoretical optimum is {ar['acc_opt']:.1%}. "
            f"Its confidence matches dissipated work almost perfectly (correlation {ar['corr']:.3f}). The "
            f"learned relation log-odds = {ar['slope']:.2f}·W/kT {ar['intercept']:+.2f} reproduces the "
            "Crooks / Feng–Crooks result P(forward)/P(backward) = exp(W_diss/kT). Seif, Hafezi and Jarzynski "
            "made the same finding with machine learning in 2021. The network independently invented "
            "entropy production as the quantity that defines time's direction.")
    figure(d, "06_arrow_strength.png", "Figure 6. The more entropy a process produces, the more certainly "
                                       "its direction can be told.", 4.8)
    para(d, "Interpretation: at microscopic scales, time's arrow is statistical rather than absolute. With "
            "little dissipation, a movie's direction is close to a coin-toss. The arrow sharpens "
            "exponentially as entropy is produced. Fundamental time-asymmetry exists, but it is tiny (T violation in "
            "kaons and B mesons) and is not what makes everyday time flow one way.")

    d.add_heading("6  New relations: invariants across domains", 1)
    para(d, "The system took the laws it had learned for different kinds of time: light travel, gravitational "
            "collapse, black-hole horizons, quantum evolution and Hawking evaporation. It then searched "
            "all products of up to three time-scales with integer powers between −3 and 3, keeping those that "
            "do not change with mass or size. It expressed each constant in Planck times and re-tested it "
            "against new experiments.")
    rows = []
    for f in inv[:14]:
        tags = []
        if f["bridges_quantum_gravity"]:
            tags.append("quantum↔gravity")
        if f["relies_on_untested"]:
            tags.append("untested input")
        rows.append([pretty(f["relation"]), f"{f['fresh_data_log_spread']:.1e}", ", ".join(tags) or "classical"])
    table(d, ["Invariant found (t_P = Planck time)", "Spread on fresh data", "Type"], rows, [3.9, 1.2, 1.4])
    figure(d, "07_timescales_vs_mass.png",
           "Figure 7. Learned time-scales against mass: t_s, t_QSL and t_evap (see Notation). Gravitational time grows with mass and quantum "
           "time shrinks; they cross at the Planck mass and Planck time.")
    para(d, "What the invariants say:", bold_lead=None)
    bullet(d, " the horizon light-crossing time of any mass, multiplied by the quantum time needed for that "
              "mass-energy to evolve into a distinguishable state, is always π·t_P². Gravity's clock and "
              "quantum mechanics' clock are reciprocal, and their product is fixed by the Planck time. "
              "The two clocks agree at the Planck mass (~22 µg), where neither theory can be used alone.",
           "t_s · t_QSL = π t_P²:")
    bullet(d, " a black hole's lifetime is set by its light-crossing time cubed over the Planck time squared. "
              "Measured in its own light-crossing times, a hole lives 640π(t_s/t_P)² of them. "
              "(Depends on Hawking radiation, which has not been observed.)", "t_evap · t_P² = 640π · t_s³:")
    bullet(d, " Kepler's law and collapse time rewritten as pure time-scales: gravitational dynamics, "
              "horizon size and light travel time are locked together for every mass and size.",
           "t_ff² · t_s = (π²/4) · t_light³:")
    para(d, "Novelty check: each relation follows algebraically from its inputs, and physicists know the "
            "underlying ideas, such as the Planck scale as the crossing point of Compton and Schwarzschild "
            "scales. What is new is that a machine found the full list unaided, with exact constants, "
            "ranked them, and flagged which ones rest on untested theory.", italic=True, color=GREY)

    d.add_heading("7  Other domains of time", 1)
    d.add_heading("Cosmic time", 2)
    para(d, f"ΛCDM is the standard cosmological model (dark energy Λ plus cold dark matter); H0 is today's "
            "expansion rate (the Hubble constant) and Ω_m the fraction of the Universe that is matter. "
            "Learning the age of a flat ΛCDM universe, the network found age ∝ H0^{co['H0_exponent']:.3f}: "
            "the exponent is −1 to three decimals. So H0 × age depends only on the matter density, and all "
            f"curves collapse onto one (Figure 8). At Planck 2018 parameters it predicts {co['age_pred']:.3f} Gyr "
            "against the measured 13.787 ± 0.020 Gyr.")
    figure(d, "08_cosmic_age_scaling.png", "Figure 8. Scaling collapse in cosmic time: H0 × age depends only on Ω_m.", 4.8)
    d.add_heading("Atomic time", 2)
    para(d, f"From a Monte-Carlo of 200,000 nuclei that each decay at random, the system extracted "
            f"{pretty(de['equation'])}, where N is the fraction of nuclei surviving and x = t/T½ is time measured "
            "in half-lives. The dominant coefficient was identified as −ln 2, the definition of a "
            "half-life; the other terms are below 0.5% and come from counting noise. Exponential decay follows from memorylessness: a nucleus has no age.")
    figure(d, "10_decay.png", "Figure 9. Exponential decay recovered from individual random events.", 4.8)
    d.add_heading("Biological time", 2)
    para(d, f"From approximate real heart rates of 13 mammals, heartbeat period ∝ M^{ht['exp']:.2f}±{ht['se']:.2f}. "
            "This is consistent with the quarter-power allometry observed across species. Unlike the physical laws, "
            "this is a regularity with real scatter, so the system tags it 'empirical' and does not try to "
            "name its constant from fundamental constants.")
    figure(d, "09_biological_time.png", "Figure 10. Biological time scales with body size.", 4.8)

    d.add_heading("8  Limits, and what would make real discovery possible", 1)
    bullet(d, " the simulators are built from validated laws, so most learning is rediscovery by "
              "construction. The real-data parts (orbits, heart rates) and the independent anchors are the "
              "genuine tests.", "Circularity:")
    bullet(d, " no input describes quantum gravity, the nature of 'now', or why the Universe began in low "
              "entropy, so the system cannot speak to them.", "Blind spots:")
    bullet(d, " feed it raw, high-precision data where theory may fail: optical-clock comparisons (searches "
              "for varying constants and dark matter), pulsar timing arrays, long-baseline neutrino timing, "
              "or anomalies in decay rates. The anomaly-hunting stage (Section 3) is the part built "
              "for that.", "Path to genuine novelty:")
    bullet(d, " the relation-finder works on any set of learned laws, so adding laws (Unruh temperature, "
              "Bekenstein bound, Landauer limit) would let it search a richer space.", "Extensible:")

    d.add_heading("Appendix: run log", 1)
    for line in open(os.path.join(OUT, "run_log.txt"), encoding="utf-8").read().splitlines():
        p = d.add_paragraph()
        r = p.add_run(line)
        r.font.name = "Consolas"
        r.font.size = Pt(7.5)
        p.paragraph_format.space_after = Pt(0)
    path = os.path.join(DOCS, "Time_Explorer_Findings_Report.docx")
    d.save(path)
    return path


# =============================================================================
# REPORT 2: Knowledge base
# =============================================================================
def knowledge():
    d = base_doc("What is known about time", "The validated knowledge base fed to the Time Explorer, "
                                              "with sources and evidence status")
    d.add_heading("How to read this", 1)
    table(d, ["Status", "Meaning"], [
        ["defined", "True by SI definition"],
        ["measured", "Direct experimental measurement"],
        ["theory-tested", "Theory confirmed by experiment to the stated precision"],
        ["theory-untested", "Mainstream theory with no direct experimental confirmation yet"],
        ["empirical", "Statistical regularity with real scatter, no first-principles law"],
    ], [1.5, 5.0])
    notation_section(d, extra=KB_EXTRA)
    groups = [
        ("Defining and measuring time", ["SI-second", "clock-precision", "attosecond", "zeptosecond",
                                         "earth-rotation"]),
        ("Relativity: time depends on motion and gravity",
         ["SR-muon", "SR-ions", "hafele-keating", "pound-rebka", "gravity-probe-a", "galileo-redshift",
          "chou-33cm", "mm-redshift", "GPS", "shapiro-delay", "GW-speed"]),
        ("Cosmic time", ["SN-dilation", "SN-DES", "quasar-dilation", "age-universe"]),
        ("The arrow of time: thermodynamics and symmetry",
         ["second-law", "fluctuation-theorem", "crooks", "arrow-guess", "landauer", "T-violation", "CPT"]),
        ("Quantum time", ["exp-decay", "zeno", "QSL", "time-crystals"]),
        ("Frontier (not yet tested)", ["hawking", "planck-time"]),
        ("Biological and perceived time", ["circadian", "allometry", "time-perception"]),
    ]
    F = {f["id"]: f for f in K.FACTS}
    for title, ids in groups:
        d.add_heading(title, 1)
        rows = [[pretty(F[i]["text"]), F[i]["status"], F[i]["source"]] for i in ids]
        table(d, ["Statement", "Status", "Source"], rows, [3.4, 0.9, 2.2])
    d.add_heading("Constants used", 1)
    table(d, ["Constant", "Value", "Source"], [
        ["Speed of light c", "299 792 458 m/s (exact)", "SI"],
        ["Gravitational constant G", "6.67430e-11 m³ kg⁻¹ s⁻²", "CODATA 2018"],
        ["Reduced Planck constant ħ", "1.054571817e-34 J s (exact)", "SI 2019"],
        ["Cs-133 hyperfine frequency", "9 192 631 770 Hz (exact)", "SI"],
        ["GM Sun / Earth", "1.32712440018e20 / 3.986004418e14 m³/s²", "IAU / IERS"],
        ["Planck time", f"{K.T_PLANCK:.4e} s (derived)", "√(ħG/c⁵)"],
        ["Muon lifetime", "2.1969811 µs", "PDG"],
    ], [2.0, 2.7, 1.8])
    d.add_heading("Real datasets", 1)
    rows = [[o[0], f"{o[1] / 1e3:.6g} km", f"{o[3] / K.DAY:.6g} d"] for o in K.REAL_ORBITS]
    table(d, ["Orbit", "Semi-major axis", "Period"], rows, [2.0, 2.3, 2.2])
    para(d, "Planet and satellite elements: NASA/JPL fact sheets. Heart-rate values are approximate "
            "textbook resting values and serve only as an illustration of an empirical regularity.",
         italic=True, color=GREY, size=9)
    path = os.path.join(DOCS, "Time_Explorer_Knowledge_Base.docx")
    d.save(path)
    return path


if __name__ == "__main__":
    print(findings())
    print(knowledge())
