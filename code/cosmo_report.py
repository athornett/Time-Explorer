"""Figures, summary and Word report for the model-free cosmology experiment (cosmo_free.py)."""
import json
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from docx.enum.text import WD_ALIGN_PARAGRAPH

import run  # palette and plot style
import report as RP

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "results")
FIG = os.path.join(OUT, "figures")
S, INK, INK2 = run.S, run.INK, run.INK2
NAMES = {"late": "Late-Universe data only", "late+cmb": "Late data + CMB angle",
         "ladder+cmb": "Late data + CMB + Cepheid ladder"}
PLANCK_AGE, PLANCK_ERR = 13.787, 0.020


def load():
    V = {}
    for v in NAMES:
        p = os.path.join(OUT, f"cosmo_free_{v}.json")
        if os.path.exists(p):
            r = json.load(open(p))
            V[v] = r["variants"][v]
            base = r
    return V, base


def stat(x):
    x = np.asarray(x, float)
    x = x[np.isfinite(x)]
    lo, med, hi = np.percentile(x, [16, 50, 84])
    return dict(med=float(med), lo=float(lo), hi=float(hi), sd=float(x.std(ddof=1)), real=None)


def lookback_to(m, zi, zt):
    """Lookback time (Gyr) to redshift zt from a member's tabulated E(z) on the inside grid."""
    E = np.array(m["E"])
    f = 1 / ((1 + zi) * E)
    t = np.concatenate([[0], np.cumsum(0.5 * (f[1:] + f[:-1]) * np.diff(zi))]) * 977.792 / m["H0"]
    return float(np.interp(zt, zi, t))


def summarise(V, zi):
    out = {}
    for v, r in V.items():
        ms = r["members"]
        for m in ms:
            m["t_transition"] = lookback_to(m, zi, m["z_transition"])
        s = {k: stat([m[k] for m in ms]) for k in
             ["H0", "n", "age_nfit", "age_matter", "age_radiation", "t_data", "z_transition", "t_transition", "rd",
              "gal_lookback", "gal_dc_gly"]}
        for k in s:
            s[k]["real"] = ms[0][k]           # member 0 was fitted to the unperturbed real data
        terms = [tuple(i for i, c in enumerate(m["sindy"]["xi"]) if c != 0) for m in ms]
        uniq, cnt = np.unique(np.array([str(t) for t in terms]), return_counts=True)
        s["sindy_terms"] = dict(zip(uniq.tolist(), cnt.tolist()))
        s["sindy_real"] = ms[0]["sindy"]
        s["chi2_real"] = ms[0]["chi2"]
        s["lcdm"] = {k: r["lcdm"][k] for k in ["H0", "om", "age_full", "chi2", "rd", "z_transition",
                                               "gal_lookback", "gal_dc_gly"]}
        out[v] = s
    return out


def figures(V, base, summ):
    zi = np.array(base["z_grid_inside"])
    cc = np.array(base["cc"])
    # C1: expansion history H(z)/(1+z): falling = decelerating, rising = accelerating
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.3))
    ax = axs[0]
    for i, v in enumerate([v for v in ["late+cmb", "ladder+cmb"] if v in V]):
        ms = V[v]["members"]
        Hz = np.array([m["H0"] * np.array(m["E"]) for m in ms]) / (1 + zi)
        lo, med, hi = np.percentile(Hz, [16, 50, 84], axis=0)
        ax.fill_between(zi, lo, hi, color=S[i], alpha=0.25, lw=0)
        ax.plot(zi, med, color=S[i], ls=["-", "--"][i], label=f"Network: {NAMES[v][0].lower() + NAMES[v][1:]}")
    l = V["late+cmb"]["lcdm"] if "late+cmb" in V else None
    if l:
        ax.plot(zi, l["H0"] * np.array(l["E"]) / (1 + zi), color=INK, ls=":", lw=1.8, label="ΛCDM fit (comparison)")
    ax.errorbar(cc[:, 0], cc[:, 1] / (1 + cc[:, 0]), yerr=cc[:, 2] / (1 + cc[:, 0]), fmt="s", color=S[3],
                ms=5, capsize=2, mec=INK2, label="Cosmic chronometers (data)")
    ax.set_xlabel("Redshift z")
    ax.set_ylabel("H(z)/(1+z)  (km/s/Mpc)")
    ax.set_title("Expansion history learned without a model")
    ax.legend(fontsize=8, loc="upper right")
    ax.set_ylim(45, 95)
    ax = axs[1]
    for i, v in enumerate([v for v in ["late", "late+cmb"] if v in V]):
        q = np.array([m["q"] for m in V[v]["members"]])
        lo, med, hi = np.percentile(q, [16, 50, 84], axis=0)
        ax.fill_between(zi, lo, hi, color=S[i + 2], alpha=0.25, lw=0)
        ax.plot(zi, med, color=S[i + 2], ls=["-", "--"][i], label=f"Network: {NAMES[v][0].lower() + NAMES[v][1:]}")
    if l:
        ax.plot(zi, l["q"], color=INK, ls=":", lw=1.8, label="ΛCDM fit (comparison)")
    ax.axhline(0, color=INK2, lw=1)
    ax.text(2.25, 0.04, "slowing down", ha="right", va="bottom", fontsize=8, color=INK2)
    ax.text(2.25, -0.04, "speeding up", ha="right", va="top", fontsize=8, color=INK2)
    ax.set_xlabel("Redshift z")
    ax.set_ylabel("Deceleration parameter q(z)")
    ax.set_title("When did the expansion start to accelerate?")
    ax.set_ylim(-1.0, 1.0)
    ax.legend(fontsize=8, loc="lower right")
    run.save(fig, "11_cosmo_expansion.png")

    # C2: age of the Universe by variant
    fig, ax = plt.subplots(figsize=(7.5, 4.0))
    rows = []
    for v in NAMES:
        if v not in summ:
            continue
        s = summ[v]
        if v == "late":
            rows.append((f"{NAMES[v]}\n(assume matter-like early Universe)", s["age_matter"], S[0], "o"))
            rows.append((f"{NAMES[v]}\n(assume radiation-like early Universe)", s["age_radiation"], S[0], "v"))
            rows.append((f"{NAMES[v]}\n(time since z = 2.4 only: lower limit)", s["t_data"], S[0], "<"))
        else:
            rows.append((NAMES[v] + "\n(early expansion learned from CMB)", s["age_nfit"], S[1 if v == "late+cmb" else 2], "s"))
    for j, (lab, s, c, mk) in enumerate(rows):
        ax.errorbar(s["med"], j, xerr=[[s["med"] - s["lo"]], [s["hi"] - s["med"]]], fmt=mk, color=c, ms=8,
                    capsize=4, mec=INK2)
        ax.text(s["hi"] + 0.08, j, f"{s['med']:.2f}", va="center", fontsize=8, color=INK)
    ax.axvspan(PLANCK_AGE - PLANCK_ERR, PLANCK_AGE + PLANCK_ERR, color=INK2, alpha=0.25)
    ax.axvline(PLANCK_AGE, color=INK, ls=":", lw=1.5)
    ax.text(PLANCK_AGE + 0.05, len(rows) - 0.4, "Planck ΛCDM\n13.787 Gyr", fontsize=8, color=INK, va="top")
    ax.set_yticks(range(len(rows)))
    ax.set_yticklabels([r[0] for r in rows], fontsize=8)
    ax.invert_yaxis()
    ax.set_xlabel("Age of the Universe (billion years)")
    ax.set_title("Age of the Universe without a cosmological model")
    run.save(fig, "12_cosmo_age.png")

    # C3: the distance question - light-travel distance vs present (comoving) distance
    v = "late+cmb" if "late+cmb" in V else list(V)[0]
    m0 = V[v]["members"][0]
    import torch
    import cosmo_free as CF
    mdl = CF.FreeExpansion()
    # rebuild E(z) for member 0 from stored values: inside data from grid, tail from n
    zz = np.linspace(0, 20, 3000)
    Ein = np.interp(np.minimum(zz, CF.ZMAX), zi, m0["E"])
    E = Ein * np.where(zz > CF.ZMAX, ((1 + zz) / (1 + CF.ZMAX)) ** m0["n"], 1)
    H0 = m0["H0"]
    lt = np.concatenate([[0], np.cumsum(0.5 * (1 / ((1 + zz[1:]) * E[1:]) + 1 / ((1 + zz[:-1]) * E[:-1])) * np.diff(zz))]) * CF.GYR / H0
    dc = np.concatenate([[0], np.cumsum(0.5 * (1 / E[1:] + 1 / E[:-1]) * np.diff(zz))]) * CF.C_KMS / H0 * CF.MPC_GLY
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    ax.plot(zz, lt, color=S[0], ls="-", label="Light-travel distance (light-years travelled = years of travel)")
    ax.plot(zz, dc, color=S[1], ls="--", label="Distance to the galaxy today (comoving)")
    ax.plot(zz, dc / (1 + zz), color=S[2], ls="-.", label="Distance when the light left")
    zg_ = CF.Z_GAL
    ax.axvline(zg_, color=INK2, ls=":", lw=1.2)
    ax.text(zg_ - 0.2, 4, f"JADES-GS-z14-0\nz = {zg_}", ha="right", fontsize=8, color=INK2)
    for y in (np.interp(zg_, zz, lt), np.interp(zg_, zz, dc), np.interp(zg_, zz, dc / (1 + zz))):
        ax.plot([zg_], [y], "o", color=INK, ms=5)
        ax.text(zg_ + 0.3, y, f"{y:.1f}", va="center", fontsize=8)
    ax.set_xlabel("Redshift z")
    ax.set_ylabel("Billions of light-years")
    ax.set_title(f"Three distances: {np.interp(zg_, zz, lt):.1f} billion years of travel, "
                 f"{np.interp(zg_, zz, dc):.0f} billion light-years away now")
    ax.legend(fontsize=8, loc="center right")
    ax.set_xlim(0, 20)
    run.save(fig, "13_cosmo_distances.png")
    return dict(lt=float(np.interp(zg_, zz, lt)), dc=float(np.interp(zg_, zz, dc)),
                emit=float(np.interp(zg_, zz, dc / (1 + zz))))


def fmt(s, d=2):
    return f"{s['med']:.{d}f} (+{s['hi'] - s['med']:.{d}f} / −{s['med'] - s['lo']:.{d}f})"


def docx(summ, dist, base):
    d = RP.base_doc("How old is the Universe if you don't assume a model?",
                    "Follow-up experiment suggested by a correspondent: the Time Explorer learns the expansion history "
                    "directly from real observations")
    d.add_heading("Summary", 1)
    L, C = summ.get("late"), summ.get("late+cmb")
    RP.para(d, "A correspondent asked what the network would find if the standard cosmological model (ΛCDM) were removed "
               "and it were given real observations instead. This experiment does exactly that. The network is "
               "never told about matter, dark energy or the Friedmann equation; it learns the expansion rate H(z) "
               "as a free curve that must fit real supernova, galaxy-clustering and galaxy-age data.")
    if C:
        RP.bullet(d, f" age = {fmt(C['age_nfit'])} billion years, against 13.787 ± 0.020 from Planck's ΛCDM fit. "
                     f"The network's best fit to the unperturbed data gives {C['age_nfit']['real']:.2f}.",
                  "With the CMB acoustic angle:")
    if L:
        RP.bullet(d, f" the data fix only the last {fmt(L['t_data'])} billion years (since z = 2.4). The age is "
                     f"{fmt(L['age_matter'])} if the early Universe behaved like matter, {fmt(L['age_radiation'])} if "
                     "like radiation. Without early-Universe information the age cannot be pinned down by data alone.",
                  "Late-Universe data only:")
    if C:
        RP.bullet(d, f" beyond the data the network learned H ∝ (1+z)^n with n = {fmt(C['n'], 3)}. Expansion "
                     "dominated by matter has n = 1.5 and by radiation n = 2. The network was free to choose any "
                     "n from 1 upwards, and the CMB angle led it to the value for matter.",
                  "Early Universe:")
        RP.bullet(d, f" the expansion switched from slowing down to speeding up at z = {fmt(C['z_transition'])}, "
                     f"about {C['t_transition']['med']:.1f} billion years ago. Dark energy was never assumed.",
                  "Acceleration:")
    Lad = summ.get("ladder+cmb")
    if C and Lad:
        RP.bullet(d, f" adding the Cepheid distance ladder raises H0 from {C['H0']['real']:.1f} to "
                     f"{Lad['H0']['real']:.1f} km/s/Mpc and lowers the age to {fmt(Lad['age_nfit'])} billion years. "
                     f"The galaxy-age (chronometer) fit gets worse: χ² rises from {C['chi2_real']['cc']:.1f} to "
                     f"{Lad['chi2_real']['cc']:.1f} for {base['data']['n_cc']} points.", "Hubble tension:")
    RP.para(d, "Each figure gives the median of an ensemble of networks, each fitted to a statistically "
               "resampled copy of the data, with the 16th–84th percentile range in brackets.", italic=True,
            color=RP.GREY, size=9)

    d.add_heading("What went in, and what was assumed", 1)
    RP.table(d, ["Data", "What it measures", "Source"], [
        [f"{base['data']['n_sn']} Type Ia supernovae (Pantheon+), full covariance",
         "Relative distances out to z = 2.26 (the shape of the expansion)", "Scolnic et al. 2022; Brout et al. 2022"],
        [f"{base['data']['n_cal']} Cepheid-calibrated supernovae (SH0ES)", "Absolute distance scale (ladder variant only)",
         "Riess et al. 2022"],
        [f"{base['data']['n_bao']} DESI DR2 BAO distances", "Standard-ruler distances out to z = 2.33", "DESI Collaboration 2025"],
        [f"{base['data']['n_cc']} cosmic-chronometer H(z) values", "Expansion rate directly, from ages of old galaxies",
         "Moresco et al. 2012, 2015, 2016"],
        ["CMB acoustic angle 100θ* = 1.04110 ± 0.00031", "The same ruler seen at z = 1090", "Planck 2018"],
    ], [2.4, 2.4, 1.7])
    RP.para(d, "Not assumed: ΛCDM, the amount of matter or dark energy, the Friedmann equation, the Hubble "
               "constant, the supernova brightness, or the length of the BAO ruler. These are all fitted. "
               "Still assumed (some physics is unavoidable, as the correspondent expected):")
    for a in ["The Universe is uniform on large scales and light travels along the expanding space (the FLRW metric). "
              "Without this, 'the age of the Universe' has no single meaning.",
              "Space is flat. Planck and DESI find curvature below about 0.2%.",
              "Supernovae of type Ia all have the same peak brightness after standardisation (its value is fitted).",
              "The BAO ruler has the same length at all redshifts (its length is fitted).",
              "Cosmic chronometers rely on stellar-evolution models to date galaxies.",
              "CMB variants only: the BAO ruler and the CMB ruler differ by the ratio 1.0184 (weakly model-"
              "dependent), and beyond z = 2.4 the expansion follows one power law, H ∝ (1+z)^n, with n learned."]:
        RP.bullet(d, " " + a)

    d.add_heading("Results", 1)
    rows = []
    for v in NAMES:
        if v not in summ:
            continue
        s = summ[v]
        age = s["age_nfit"] if v != "late" else s["age_matter"]
        rows.append([NAMES[v], fmt(s["H0"], 1), fmt(age), fmt(s["n"]) if v != "late" else "assumed 1.5–2",
                     fmt(s["z_transition"]), f"{s['lcdm']['age_full']:.2f} (Ωm = {s['lcdm']['om']:.3f})"])
    RP.table(d, ["Data used", "H0 (km/s/Mpc)", "Age (Gyr)", "Early n", "z where acceleration starts",
                 "ΛCDM on same data: age"], rows, [1.5, 1.0, 1.2, 0.9, 1.0, 1.0])
    RP.figure(d, "11_cosmo_expansion.png", "Figure 1. Left: the expansion rate learned by the network (bands: "
              "16–84% range) against the cosmic-chronometer data. H(z)/(1+z) falls while the expansion decelerates "
              "and rises once it accelerates. Right: the deceleration parameter q(z); q < 0 means acceleration.")
    RP.figure(d, "12_cosmo_age.png", "Figure 2. The age of the Universe from each data combination, against "
              "Planck's ΛCDM value (shaded).", 5.6)

    if C:
        sr = C["sindy_real"]
        sup = {1: "", 2: "²", 3: "³", 4: "⁴"}
        parts = [(c, (f"(1+z){sup[k]}" if k else "")) for k, c in enumerate(sr["xi"]) if c != 0]
        terms = "".join((f"{abs(c):.3f}{t}" if i == 0 and c >= 0 else
                         f" {'+' if c >= 0 else '−'} {abs(c):.3f}{t}") for i, (c, t) in enumerate(parts))
        lab = {0: "1", 1: "(1+z)", 2: "(1+z)²", 3: "(1+z)³", 4: "(1+z)⁴"}
        sets = "; ".join(f"{', '.join(lab[int(k)] for k in key.strip('()').split(',') if k.strip())} "
                         f"in {n} of {sum(C['sindy_terms'].values())}" for key, n in C["sindy_terms"].items())
        d.add_heading("Did the network rediscover ΛCDM?", 1)
        RP.para(d, "As in the main study, the learned curve was distilled into an equation by sparse regression over "
                   "the terms 1, (1+z), (1+z)², (1+z)³ and (1+z)⁴. On the real data it chose "
                   f"E² = {terms}. ΛCDM predicts exactly two terms, a constant (dark energy) and (1+z)³ (matter). "
                   f"Across the ensemble the regression kept: {sets} networks.")
        RP.para(d, "The regression did not reduce the curve to ΛCDM's two terms; it keeps four. The data reach "
                   "only z ≈ 2.3, where the powers of (1+z) are strongly correlated, so several combinations "
                   "describe the curve equally well (residual about 0.3%). The honest conclusion is that the learned "
                   "history is consistent with ΛCDM (the ΛCDM fit to the same data is almost as good) but does not "
                   "single it out. Equation-finding needs data over a longer lever arm than these observations give.")
    d.add_heading("The distance question", 1)
    RP.para(d, f"For the galaxy JADES-GS-z14-0 at redshift 14.32, the learned expansion history gives a light "
               f"travel time of {dist['lt']:.2f} billion years, a present-day distance of {dist['dc']:.1f} billion "
               f"light-years, and a distance of only {dist['emit']:.2f} billion light-years when the light set off "
               f"(Figure 3). There is no contradiction: the light travelled for {dist['lt']:.1f} billion years, but "
               f"the space it crossed kept stretching behind it, so the galaxy is now about {dist['dc']:.0f} billion "
               "light-years away. "
               "Nothing moves faster than light locally; distances grow because space expands.")
    RP.figure(d, "13_cosmo_distances.png", "Figure 3. Three meanings of 'distance' for a galaxy at redshift z, from "
              "the learned expansion history.", 5.6)
    d.add_heading("Interpretation", 1)
    for b, t in [("Data alone do not fix the age. ", "Supernovae, BAO and chronometers reach only z ≈ 2.3, the last "
                  "~11 billion years. The first ~3 billion years must come from physics or from the CMB."),
                 ("With the CMB, the answer is consistent with ΛCDM. ", f"When the network may choose any expansion "
                  f"history but must match the CMB angle, it finds {C['age_nfit']['real']:.2f} billion years on the real "
                  f"data (ensemble {fmt(C['age_nfit'])}), against Planck's 13.79. It also picks n ≈ 1.5 for the early "
                  "Universe. The curve was never told the ΛCDM form, so this is a consistency test, not a re-run of the "
                  "model. It is less precise than Planck because far fewer assumptions are made."),
                 ("ΛCDM is not needed to fit the data, but nothing better was found. ", f"The free curve fits the "
                  f"supernovae, BAO and chronometers with χ² = {sum(v for k, v in C['chi2_real'].items() if k not in ('smooth',)):.0f}, "
                  f"against {sum(C['lcdm']['chi2'].values()):.0f} for a ΛCDM fit to the same data. That small "
                  "improvement is expected from the extra freedom and is not evidence against ΛCDM."),
                 ("The Hubble tension shows up. ", f"With the Cepheid ladder, H0 rises to about {Lad['H0']['real']:.0f} "
                  f"and the age falls to about {Lad['age_nfit']['real']:.1f} billion years. Even a free expansion "
                  "history cannot reconcile the ladder with the other data: the chronometer fit gets worse. That tension "
                  "between local and early-Universe measurements is a real open problem in cosmology."
                  if Lad else "The ladder variant was not run."),
                 ("Could AI find a different age? ", "Only if the data allow it. Here the network had wide freedom, "
                  "and the data still steered it to an age of roughly 13 to 14 billion years. Which end of that range "
                  "depends mainly on the Hubble constant, that is on which distance scale is trusted. A substantially "
                  "different age would need different data, or relaxing one of the assumptions above.")]:
        RP.bullet(d, t, b)
    d.add_heading("References", 1)
    for r in ["D. Scolnic et al., 'The Pantheon+ analysis: The full data set and light-curve release,' ApJ 938, 113 (2022).",
              "D. Brout et al., 'The Pantheon+ analysis: Cosmological constraints,' ApJ 938, 110 (2022).",
              "A. G. Riess et al., 'A comprehensive measurement of the local value of the Hubble constant…,' ApJL 934, L7 (2022).",
              "DESI Collaboration (M. Abdul-Karim et al.), 'DESI DR2 results II: Measurements of baryon acoustic oscillations "
              "and cosmological constraints,' arXiv:2503.14738 (2025).",
              "M. Moresco et al., JCAP 08, 006 (2012); M. Moresco, MNRAS 450, L16 (2015); M. Moresco et al., JCAP 05, 014 (2016).",
              "Planck Collaboration, 'Planck 2018 results. VI. Cosmological parameters,' A&A 641, A6 (2020).",
              "S. Carniani et al., 'Spectroscopic confirmation of two luminous galaxies at a redshift of 14,' Nature 633, 318 (2024)."]:
        RP.para(d, r, size=9)
    path = os.path.join(HERE, "..", "reports", "Time_Explorer_Cosmology_Without_A_Model.docx")
    d.save(path)
    return path


if __name__ == "__main__":
    V, base = load()
    summ = summarise(V, np.array(base["z_grid_inside"]))
    dist = figures(V, base, summ)
    json.dump(dict(summary=summ, distances=dist), open(os.path.join(OUT, "cosmo_summary.json"), "w"), indent=1)
    for v, s in summ.items():
        print(v, {k: (round(s[k]["med"], 3), round(s[k]["real"], 3)) for k in ["H0", "n", "age_nfit", "age_matter",
                                                                                "t_data", "z_transition"]},
              s["sindy_terms"], "LCDM", s["lcdm"]["H0"], s["lcdm"]["om"], s["lcdm"]["age_full"])
        print("   chi2 real", s["chi2_real"], " LCDM chi2", s["lcdm"]["chi2"])
    print("distances", dist)
    print(docx(summ, dist, base))
