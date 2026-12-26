"""Run every experiment, save results.json, run_log.txt and figures/*.png."""
import json
import os
import time

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

import experiments as E
import knowledge as K

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "results")
FIG = os.path.join(OUT, "figures")
os.makedirs(FIG, exist_ok=True)

# reference palette (fixed categorical order)
S = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
INK, INK2, GRID = "#191919", "#666666", "#e6e6e6"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 10, "axes.edgecolor": INK2,
    "axes.labelcolor": INK, "xtick.color": INK2, "ytick.color": INK2,
    "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True,
    "grid.color": GRID, "grid.linewidth": 0.8, "axes.titleweight": "bold",
    "axes.titlesize": 11, "legend.frameon": False, "figure.dpi": 150,
    "lines.linewidth": 2,
})

LOG = []


def log(s=""):
    print(s, flush=True)
    LOG.append(s)


def save(fig, name):
    fig.tight_layout()
    fig.savefig(os.path.join(FIG, name), dpi=160, facecolor="white")
    plt.close(fig)


def main():
    t0 = time.time()
    rng = np.random.default_rng(2026)
    R = {}
    log("TIME EXPLORER - self-learning networks on validated knowledge about time")
    log(f"Knowledge base: {len(K.FACTS)} sourced facts, {len(E.POWER_MODULES) + 5} learnable laws/datasets")

    R["power"] = {}
    for key, mod in E.POWER_MODULES.items():
        R["power"][key], _ = E.run_power_module(key, mod, rng, log)
    R["kepler"], _ = E.kepler_real(rng, log)
    R["dilation"], _ = E.dilation(rng, log)
    R["decay"], _ = E.decay(rng, log)
    R["cosmic"], _ = E.cosmic_age(rng, log)
    R["heart"] = E.heart(rng, log)
    R["arrow"] = E.arrow_of_time(rng, log)
    R["invariants"] = E.invariant_search(E.POWER_MODULES, rng, log)
    log(f"\nTotal run time {time.time() - t0:.0f} s")

    make_figures(R)
    with open(os.path.join(OUT, "results.json"), "w") as f:
        json.dump(R, f, indent=1, default=lambda o: str(o))
    with open(os.path.join(OUT, "run_log.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(LOG))


def make_figures(R):
    # 1. learning curves -------------------------------------------------------
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    curves = [(R["power"][k]["title"], R["power"][k]["history"]) for k in R["power"]]
    curves += [("Clock rate (speed + gravity)", R["dilation"]["history"]),
               ("Radioactive decay", R["decay"]["history"]),
               ("Age of the Universe", R["cosmic"]["history"])]
    for i, (name, h) in enumerate(curves[:8]):
        ax.plot([p["n"] for p in h], [p["nrmse"] for p in h], color=S[i % 8], marker="o",
                ms=4, label=name[:38])
    ax.set_yscale("log")
    ax.set_xlabel("Experiments the system chose to run")
    ax.set_ylabel("Test error (normalised RMSE)")
    ax.set_title("Self-directed learning: error falls as the system picks its own experiments")
    ax.legend(fontsize=7, ncol=2, loc="upper right")
    save(fig, "01_learning_curves.png")

    # 2. curiosity vs random ---------------------------------------------------
    fig, ax = plt.subplots(figsize=(6, 3.8))
    for h, c, lab in ((R["dilation"]["history"], S[0], "Curiosity (ask where unsure)"),
                      (R["dilation"]["history_random"], S[1], "Random experiments")):
        ax.plot([p["n"] for p in h], [p["nrmse"] for p in h], color=c, marker="o", ms=4, label=lab)
    ax.set_yscale("log")
    ax.set_xlabel("Number of experiments")
    ax.set_ylabel("Test error")
    ax.set_title("Clock-rate law: curiosity-driven vs random sampling")
    ax.legend()
    save(fig, "02_curiosity_vs_random.png")

    # 3. Kepler -----------------------------------------------------------------
    kp = R["kepler"]
    X = np.array(kp["X"])
    T = np.array(kp["T"])
    x = (X[:, 0] ** 3 / X[:, 1]) ** 0.5
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    ax = axs[0]
    ax.loglog(x, T / K.DAY, "o", color=S[0], ms=7, mec="white", mew=1.5, label="Real orbits")
    xx = np.logspace(np.log10(x.min() / 3), np.log10(x.max() * 30), 50)
    ax.loglog(xx, kp["k"] * xx / K.DAY, color=S[1], lw=2, label="Discovered: T = 2π√(a³/GM)")
    s2x = ((0.1255 * 8178 * K.AU) ** 3 / (4.152e6 * K.GM_SUN)) ** 0.5
    ax.loglog([s2x], [kp["s2"]["obs_yr"] * K.YEAR / K.DAY], "D", color=S[2], ms=9, mec="white",
              label="Star S2 / Sgr A* (never seen)")
    for nm in ("Moon", "Neptune", "Io", "GPS sat"):
        i = kp["names"].index(nm)
        ax.annotate(nm, (x[i], T[i] / K.DAY), textcoords="offset points", xytext=(6, -10),
                    fontsize=8, color=INK2)
    ax.set_xlabel(r"$\sqrt{a^3/GM}$  (s)")
    ax.set_ylabel("Orbital period (days)")
    ax.set_title("Kepler's 3rd law rediscovered from 17 real orbits")
    ax.legend(fontsize=8, loc="upper left")
    ax = axs[1]
    q = np.array(kp["q"])
    res = np.array(kp["resid"])
    sel = q > 1e-7
    ax.semilogx(q[sel], res[sel] * 100, "o", color=S[0], ms=7, mec="white", mew=1.5)
    qq = np.logspace(-7, -1.5, 50)
    ax.semilogx(qq, -0.5 * np.log1p(qq) * 100, color=S[1], label="Two-body theory: -0.5 ln(1+m/M)")
    ax.semilogx(qq, kp["alpha_all"] * np.log1p(qq) * 100, color=S[2], ls="--",
                label=f"Fitted by system: {kp['alpha_all']:.2f} ln(1+m/M)")
    for i in np.where(sel)[0]:
        if q[i] > 1e-4:
            ax.annotate(kp["names"][i], (q[i], res[i] * 100), textcoords="offset points",
                        xytext=(5, 4), fontsize=8, color=INK2)
    ax.set_xlabel("Mass ratio  m(orbiting) / M(central)")
    ax.set_ylabel("Residual of discovered law (%)")
    ax.set_title("Anomaly hunt: what the simple law misses")
    ax.legend(fontsize=8, loc="lower left")
    save(fig, "03_kepler_real_data.png")

    # 4. clock rate surface ------------------------------------------------------
    d = R["dilation"]
    Z = np.array(d["grid"]["Z"])
    y = np.array(d["grid"]["y"])
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    sc = axs[0].scatter(Z[:, 0], Z[:, 1], c=y, cmap="Blues_r", s=6, vmin=0, vmax=1)
    fig.colorbar(sc, ax=axs[0], label="Clock rate dτ/dt (learned)")
    axs[0].set_xlabel("Speed  v/c")
    axs[0].set_ylabel("Gravitational potential  GM/(rc²)")
    axs[0].set_title("What the network learned")
    axs[0].grid(False)
    ax = axs[1]
    labels = ["GPS gain\n(µs/day)", "33 cm clock\n(×1e-17)", "Muon lifetime\n(µs)"]
    pred = [d["gps_us_day"], d["chou_frac"] * 1e17, d["muon_us"]]
    meas = [38.6, 4.1, 64.419]
    unc = [0.1, 1.6, 0.058]
    rel = [p / m for p, m in zip(pred, meas)]
    err = [u / m for u, m in zip(unc, meas)]
    xs = np.arange(3)
    ax.errorbar(xs - 0.08, [1] * 3, yerr=err, fmt="s", color=S[1], ms=8, capsize=5, label="Real measurement ±1σ")
    ax.plot(xs + 0.08, rel, "o", color=S[0], ms=9, mec="white", mew=1.5, zorder=5,
            label="Prediction from discovered rule")
    for xi, p, m in zip(xs, pred, meas):
        ax.annotate(f"{p:.4g}\nvs {m:.4g}", (xi + 0.1, 1.08), fontsize=8, color=INK2)
    ax.set_xticks(xs, labels)
    ax.set_ylabel("Prediction / measurement")
    ax.set_title("Discovered rule vs real measurements")
    ax.legend(fontsize=8, loc="upper right")
    ax.set_ylim(0.4, 1.6)
    save(fig, "04_clock_rate_rule.png")

    # 5. arrow of time --------------------------------------------------------------
    a = R["arrow"]
    W, lg, yy = np.array(a["W"]), np.array(a["logit"]), np.array(a["y"])
    fig, axs = plt.subplots(1, 2, figsize=(10, 4))
    ax = axs[0]
    bins = np.linspace(-6, 8, 60)
    ax.hist(a["Wf"], bins, color=S[0], alpha=0.75, label="Forward movies", edgecolor="white", lw=0.5)
    ax.hist(a["Wb"], bins, color=S[1], alpha=0.75, label="Backward movies", edgecolor="white", lw=0.5, hatch="////")
    ax.set_xlabel("Dissipated work W / kT")
    ax.set_ylabel("Count")
    ax.set_title("Movies of a dragged, jiggling bead")
    ax.legend()
    ax = axs[1]
    ax.scatter(W[yy > 0.5], lg[yy > 0.5], s=5, color=S[0], alpha=0.5, label="Forward")
    ax.scatter(W[yy < 0.5], lg[yy < 0.5], s=7, color=S[1], alpha=0.5, label="Backward", marker="^")
    ww = np.linspace(-6, 8, 10)
    ax.plot(ww, ww, color=INK, lw=2, label="Crooks theory: log-odds = W/kT")
    ax.plot(ww, a["slope"] * ww + a["intercept"], color=S[2], lw=2, ls="--",
            label=f"Network: {a['slope']:.2f}·W/kT {a['intercept']:+.2f}")
    ax.set_xlabel("Dissipated work W / kT  (never shown to the network)")
    ax.set_ylabel("Network's log-odds 'this runs forward'")
    ax.set_title(f"Network rediscovers entropy production ({a['acc']:.1%} acc.)")
    ax.legend(fontsize=8, loc="upper left")
    save(fig, "05_arrow_of_time.png")

    fig, ax = plt.subplots(figsize=(6, 3.8))
    sw = a["sweep"]
    ax.plot([s["mean_Wdiss"] for s in sw], [s["acc"] for s in sw], "o-", color=S[0], ms=7, mec="white")
    ax.set_xlabel("Mean entropy produced  ⟨W_diss⟩/kT")
    ax.set_ylabel("Best possible accuracy at\nguessing time's direction")
    ax.set_title("The arrow of time is as sharp as the entropy produced")
    ax.set_ylim(0.5, 1.0)
    save(fig, "06_arrow_strength.png")

    # 6. time-scales vs mass -------------------------------------------------------------
    fig, ax = plt.subplots(figsize=(7.5, 4.5))
    M = np.logspace(-12, 42, 200)
    mods = E.POWER_MODULES
    lines = [("horizon_time", "Horizon light-crossing  t_s ∝ M", S[0]),
             ("quantum_speed_limit", "Quantum speed limit  t_QSL ∝ 1/M", S[1]),
             ("hawking", "Hawking lifetime  t_evap ∝ M³ (untested)", S[2])]
    for key, lab, c in lines:
        t = E.eval_law(mods[key], mods[key]["base"](M, M))
        ax.loglog(M, t, color=c, label=lab)
    ax.axhline(K.T_PLANCK, color=INK2, ls=":", lw=1.5)
    ax.text(1e30, K.T_PLANCK * 3, "Planck time", color=INK2, fontsize=8)
    mP = np.sqrt(K.HBAR * K.C / K.G)
    ax.axvline(mP, color=INK2, ls=":", lw=1.5)
    ax.text(mP * 2, 1e60, "Planck mass", color=INK2, fontsize=8)
    ax.axhline(13.787 * K.GYR, color=S[3], ls="--", lw=1.5)
    ax.text(1e-11, 13.787 * K.GYR * 5, "Age of Universe", color=INK2, fontsize=8)
    ax.loglog([1.989e30], [E.eval_law(mods["horizon_time"], np.array([[1.989e30]]))[0]], "o",
              color=S[0], ms=7, mec="white")
    ax.annotate("Sun", (1.989e30, 1e-5), color=INK2, fontsize=8, xytext=(5, -12), textcoords="offset points")
    ax.set_ylim(1e-60, 1e100)
    ax.set_xlabel("Mass (kg)")
    ax.set_ylabel("Time-scale (s)")
    ax.set_title("Learned time-scales meet at the Planck scale")
    ax.legend(fontsize=8, loc="upper left")
    save(fig, "07_timescales_vs_mass.png")

    # 7. cosmology collapse -------------------------------------------------------------
    c = R["cosmic"]["collapse"]
    fig, ax = plt.subplots(figsize=(6, 3.8))
    for i, (H, ht) in enumerate(zip(c["H"], c["Ht"])):
        ax.plot(c["Om"], ht, color=S[i], lw=2 + (2 - i), label=f"H0 = {H} km/s/Mpc")
    ax.axvline(0.3111, color=INK2, ls=":", lw=1.5)
    ax.text(0.315, max(c["Ht"][0]) * 0.98, "Planck 2018", color=INK2, fontsize=8)
    ax.set_xlabel("Matter density Ω_m")
    ax.set_ylabel("H0 × age  (dimensionless)")
    ax.set_title("Curves collapse: the age is set by 1/H0 × f(Ω_m)")
    ax.legend()
    save(fig, "08_cosmic_age_scaling.png")

    # 8. heart ----------------------------------------------------------------------------
    h = R["heart"]
    fig, ax = plt.subplots(figsize=(6, 3.8))
    Mh, P = np.array(h["M"]), np.array(h["period"])
    ax.loglog(Mh, P, "o", color=S[5], ms=7, mec="white", mew=1.5, label="Approx. resting values")
    mm = np.logspace(-2, 4, 20)
    ax.loglog(mm, h["k"] * mm ** h["exp"], color=S[0], label=f"Fit: M^{h['exp']:.2f}±{h['se']:.2f}")
    for nm, m_, p_ in zip(h["names"], Mh, P):
        if nm in ("Mouse", "Human", "Elephant", "Horse"):
            ax.annotate(nm, (m_, p_), xytext=(5, -10), textcoords="offset points", fontsize=8, color=INK2)
    ax.set_xlabel("Body mass (kg)")
    ax.set_ylabel("Heartbeat period (s)")
    ax.set_title("Biological time: a regularity, not a law")
    ax.legend()
    save(fig, "09_biological_time.png")

    # 9. decay --------------------------------------------------------------------------------
    fig, ax = plt.subplots(figsize=(6, 3.8))
    xx = np.linspace(0, 6, 100)
    ax.semilogy(xx, 2 ** -xx, color=S[0], label="Discovered: ln N = −ln2 · t/T½")
    rng = np.random.default_rng(1)
    xs = np.sort(rng.uniform(0, 6, 40))
    ax.semilogy(xs, K.oracle_decay(xs[:, None], rng), "o", color=S[1], ms=5, mec="white",
                label="Simulated nuclei (Monte-Carlo)")
    ax.set_xlabel("Time / half-life")
    ax.set_ylabel("Fraction surviving")
    ax.set_title("Memoryless randomness → exponential clock")
    ax.legend()
    save(fig, "10_decay.png")


if __name__ == "__main__":
    main()
