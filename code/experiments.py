"""Experiments: each one lets the networks learn from validated knowledge,
distil a rule, check it against real measurements, and hunt for anomalies."""
import itertools
from fractions import Fraction
from math import gcd

import numpy as np
import torch
import torch.nn as nn

import knowledge as K
from learner import (Ensemble, active_learn, distill_power_law, encode,
                     solve_constants, identify_number, fmt_monomial,
                     sparse_discover, name_coefficient, sample_box)

LOG10 = lambda y: np.log10(y)

# ----------------------------------------------------------------------------
# Module definitions
# ----------------------------------------------------------------------------
L_, M_, T_ = [0, 1, 0], [1, 0, 0], [0, 0, 1]
E_ = [1, 2, -2]
GM_ = [0, 3, -2]
NONE_ = [0, 0, 0]

POWER_MODULES = {
    "free_fall": dict(
        title="Gravitational free-fall (collapse) time", status="theory-tested",
        inputs=["M", "r"], bounds=[(1e20, 1e40), (1e5, 1e18)], log_in=[True, True],
        dims=[M_, L_], oracle=K.oracle_free_fall, y_tf=LOG10,
        base=lambda M, r: np.stack([M, r], 1), symbol="t_ff"),
    "light_time": dict(
        title="Light travel time", status="measured",
        inputs=["r"], bounds=[(1.0, 1e20)], log_in=[True], dims=[L_],
        oracle=K.oracle_light_time, y_tf=LOG10,
        base=lambda M, r: np.stack([r], 1), symbol="t_light"),
    "horizon_time": dict(
        title="Black-hole horizon light-crossing time r_s/c", status="theory-tested",
        inputs=["M"], bounds=[(1.0, 1e40)], log_in=[True], dims=[M_],
        oracle=K.oracle_schwarzschild_time, y_tf=LOG10,
        base=lambda M, r: np.stack([M], 1), symbol="t_s"),
    "hawking": dict(
        title="Hawking evaporation time", status="theory-untested",
        inputs=["M"], bounds=[(1e10, 1e40)], log_in=[True], dims=[M_],
        oracle=K.oracle_hawking, y_tf=LOG10,
        base=lambda M, r: np.stack([M], 1), symbol="t_evap"),
    "quantum_speed_limit": dict(
        title="Quantum orthogonalisation time (simulated Schroedinger evolution)",
        status="theory-tested",
        inputs=["Delta"], bounds=[(1e-25, 1e-15)], log_in=[True], dims=[E_],
        oracle=K.oracle_qsl, y_tf=LOG10,
        # rest-energy version: level splitting Delta = 2 M c^2 -> mean energy Mc^2
        base=lambda M, r: np.stack([2 * M * K.C**2], 1), symbol="t_QSL"),
    "sn_time_dilation": dict(
        title="Cosmological time dilation of supernova light curves", status="theory-tested",
        inputs=["(1+z)"], bounds=[(1.0, 2.5)], log_in=[True], dims=[NONE_],
        oracle=K.oracle_sn_stretch, y_tf=LOG10, out_dim=np.array([0, 0, 0]),
        symbol="stretch"),
}


# ----------------------------------------------------------------------------
# Generic power-law pipeline
# ----------------------------------------------------------------------------
def run_power_module(key, mod, rng, log):
    log(f"\n[{key}] {mod['title']}  (status: {mod['status']})")
    ens, X, y, hist = active_learn(mod, rng, log=log)
    d = distill_power_law(ens, mod, X, y, rng)
    res = dict(key=key, title=mod["title"], status=mod["status"], history=hist,
               n_experiments=len(X), distill=d)
    if not d["ok"]:
        log(f"    no clean power law; raw exponents {d['exps_raw']}")
        return res, ens
    out_dim = mod.get("out_dim", np.array([0, 0, 1]))
    sol, cval = solve_constants(d["exps"], mod["dims"], out_dim)
    prefactor = d["k"] / cval
    ident = identify_number(prefactor, rel_tol=max(5 * d["k_rel_se"], 2e-4))
    const_str = fmt_monomial(["G", "c", "hbar"], sol)
    rule = f"{mod['symbol']} = {ident['expr'] if ident else f'{prefactor:.5g}'}"
    if const_str:
        rule += f" * {const_str}"
    rule += " * " + fmt_monomial(mod["inputs"], d["exps"])
    log(f"    network exponents {np.round(d['exps_raw'], 4)} -> {[str(e) for e in d['exps']]}")
    log(f"    RULE: {rule}   (prefactor {prefactor:.6g}, id err {ident['rel_err'] if ident else 'n/a'})")
    res.update(rule=rule, prefactor=prefactor, const_exps=[str(s) for s in sol],
               identified=ident, exps=[str(e) for e in d["exps"]])
    # once the constant is identified, the rule uses the exact symbolic value
    k_exact = ident["value"] * cval if ident else d["k"]
    mod["law"] = (k_exact, [float(e) for e in d["exps"]])
    return res, ens


def eval_law(mod, X):
    k, ex = mod["law"]
    return k * np.prod([X[:, i] ** p for i, p in enumerate(ex)], axis=0)


# ----------------------------------------------------------------------------
# Experiment A: Kepler from REAL orbital data + anomaly hunt + extrapolation
# ----------------------------------------------------------------------------
def kepler_real(rng, log):
    log("\n[kepler_real] Orbital periods from 17 real orbits (planets, moons, satellites)")
    names = [o[0] for o in K.REAL_ORBITS]
    X = np.array([[o[1], o[2]] for o in K.REAL_ORBITS])
    T = np.array([o[3] for o in K.REAL_ORBITS])
    m = np.array([o[4] for o in K.REAL_ORBITS])
    mod = dict(bounds=[(X[:, 0].min(), X[:, 0].max()), (X[:, 1].min(), X[:, 1].max())],
               log_in=[True, True], dims=[L_, GM_], inputs=["a", "GM"], symbol="T")
    ens = Ensemble(2, n=7, seed=3).fit(encode(X, [1, 1]), np.log10(T), steps=1500)
    # distil on the data points themselves (no oracle exists: data is all we have)
    mu, _ = ens.predict(encode(X, [1, 1]))
    A = np.column_stack([np.log10(X), np.ones(len(X))])
    coef, *_ = np.linalg.lstsq(A, mu, rcond=None)
    exps = [Fraction(c).limit_denominator(6) for c in coef[:2]]
    shape = X[:, 0] ** float(exps[0]) * X[:, 1] ** float(exps[1])
    k = float(np.exp(np.median(np.log(T / shape))))
    ident = identify_number(k, 2e-3)
    rule = f"T = {ident['expr']} * a^{exps[0]} GM^{exps[1]}"
    log(f"    network exponents {np.round(coef[:2], 4)} -> {[str(e) for e in exps]};  RULE: {rule}")

    # anomaly hunt: residuals vs orbiter/central mass ratio
    resid = np.log(T / (k * shape))
    q = m / X[:, 1]
    sel = q > 1e-6
    alpha_all = float(np.sum(resid[sel] * np.log1p(q[sel])) / np.sum(np.log1p(q[sel]) ** 2))
    nm = sel & (np.array(names) != "Moon")
    alpha_nomoon = float(np.sum(resid[nm] * np.log1p(q[nm])) / np.sum(np.log1p(q[nm]) ** 2))
    log(f"    anomaly: residual ~ alpha*ln(1+m/M); alpha = {alpha_all:.3f} (all), "
        f"{alpha_nomoon:.3f} (excluding Moon); two-body theory: -0.5")

    # extrapolation: star S2 around Sgr A* (GM 4e6 x bigger than any training point)
    a_s2 = 0.1255 * 8178 * K.AU
    gm_s2 = 4.152e6 * K.GM_SUN
    T_s2_obs = 16.0518 * K.YEAR
    xs2 = np.array([[a_s2, gm_s2]])
    net_s2 = 10 ** ens.predict(encode(xs2, [1, 1]))[0][0]
    rule_s2 = k * a_s2 ** float(exps[0]) * gm_s2 ** float(exps[1])
    log(f"    extrapolation to star S2 around Sgr A*: observed {T_s2_obs / K.YEAR:.2f} yr, "
        f"rule {rule_s2 / K.YEAR:.2f} yr, raw network {net_s2 / K.YEAR:.3g} yr")
    return dict(names=names, X=X.tolist(), T=T.tolist(), q=q.tolist(), resid=resid.tolist(),
                net_exps=coef[:2].tolist(), exps=[str(e) for e in exps], k=k, rule=rule,
                identified=ident, alpha_all=alpha_all, alpha_nomoon=alpha_nomoon,
                s2=dict(obs_yr=T_s2_obs / K.YEAR, rule_yr=rule_s2 / K.YEAR, net_yr=net_s2 / K.YEAR)), ens


# ----------------------------------------------------------------------------
# Experiment B: How motion and gravity combine to slow clocks
# ----------------------------------------------------------------------------
def dilation(rng, log):
    log("\n[clock_rate] How speed and gravity together change the rate of time")
    mod = dict(bounds=[(0.0, 0.95), (0.0, 0.35)], log_in=[False, False],
               oracle=K.oracle_schwarzschild_dilation,
               valid=lambda X: 1 - 2 * X[:, 1] - X[:, 0] ** 2 > 0.04)
    ens, X, y, hist = active_learn(mod, rng, log=log)
    log("    control run: same budget, random experiments instead of curiosity")
    _, _, _, hist_rand = active_learn(mod, np.random.default_rng(99), log=log, strategy="random")
    # distil from the network's knowledge
    Z = sample_box(mod["bounds"], mod["log_in"], 4000, rng)
    Z = Z[mod["valid"](Z)]
    yn, _ = ens.predict(Z)
    lib = [("1", lambda Z: np.ones(len(Z))), ("b", lambda Z: Z[:, 0]),
           ("b^2", lambda Z: Z[:, 0] ** 2), ("phi", lambda Z: Z[:, 1]),
           ("b^4", lambda Z: Z[:, 0] ** 4), ("phi^2", lambda Z: Z[:, 1] ** 2),
           ("b^2*phi", lambda Z: Z[:, 0] ** 2 * Z[:, 1]), ("sqrt(phi)", lambda Z: np.sqrt(Z[:, 1]))]
    tfs = [("rate", yn), ("rate^2", yn ** 2), ("ln(rate)", np.log(np.clip(yn, 1e-6, None))),
           ("1/rate", 1 / np.clip(yn, 1e-6, None))]
    raw = {"rate": y, "rate^2": y ** 2, "ln(rate)": np.log(y), "1/rate": 1 / y}
    best = sparse_discover(Z, tfs, lib, thresholds=(5e-3, 2e-2, 5e-2, 1e-1), refit=(X, raw))
    named = {n: (v, name_coefficient(v, 1e-2)) for n, v in zip(best["names"], best["xi"]) if v != 0}
    log(f"    discovered: {best['equation']}  (R^2={best['r2']:.7f})")
    log(f"    coefficients identified as: {{{', '.join(f'{n}: {c[1]}' for n, c in named.items())}}}")

    # Use the *discovered* rule: rate^2 = c0 + c_b b^2 + c_phi phi  (exact symbolic coefficients)
    from learner import SPECIAL

    def coef(term):  # use the exact identified constant when one was found
        if term not in named:
            return 0.0
        v, nm = named[term]
        return (-1 if nm and nm[0] == "-" else 1) * SPECIAL[nm[1:]] if nm else v

    def D(beta2, phi):  # deficit 1 - rate^2 according to the discovered rule
        return -(coef("b^2") * beta2 + coef("phi") * phi)

    # GPS prediction
    a = 26_561.75e3
    phi_s, b2_s = K.GM_EARTH / (a * K.C**2), K.GM_EARTH / a / K.C**2
    Re = K.R_EARTH_EQ
    phi_g = K.GM_EARTH / (Re * K.C**2) * (1 + 0.5 * 1.08263e-3)  # J2 oblateness term on equator
    b2_g = (K.OMEGA_EARTH * Re / K.C) ** 2
    D_s, D_g = D(b2_s, phi_s), D(b2_g, phi_g)
    frac = (D_g - D_s) / (np.sqrt(1 - D_s) + np.sqrt(1 - D_g))
    gps_us = frac * K.DAY * 1e6
    factory = 10.23 * (1 - frac)
    # Chou 2010: two clocks 33 cm apart at Earth's surface
    r1, r2 = 6.371e6, 6.371e6 + 0.33
    p1, p2 = K.GM_EARTH / (r1 * K.C**2), K.GM_EARTH / (r2 * K.C**2)
    chou = (D(0, p1) - D(0, p2)) / 2
    # muon storage ring
    g = K.ANCHORS["muon_lifetime_us"]["gamma"]
    b2 = 1 - 1 / g**2
    muon = K.TAU_MUON * 1e6 / np.sqrt(1 - D(b2, 0))
    log(f"    GPS prediction: {gps_us:.2f} us/day gained (measured 38.6); "
        f"factory frequency {factory:.11f} MHz (actual 10.22999999543)")
    log(f"    33 cm optical-clock prediction {chou:.2e} (measured 4.1 +/- 1.6 e-17)")
    log(f"    muon lifetime at gamma 29.327: {muon:.3f} us (measured 64.419 +/- 0.058)")
    return dict(history=hist, history_random=hist_rand, equation=best["equation"], r2=best["r2"],
                xi_network=[float(v) for v in best.get("xi_network", best["xi"])], names=best["names"],
                named={n: c[1] for n, c in named.items()},
                gps_us_day=gps_us, gps_factory_MHz=factory, chou_frac=chou, muon_us=muon,
                grid=dict(Z=Z.tolist(), y=yn.tolist())), ens


# ----------------------------------------------------------------------------
# Experiment C: radioactive decay from a Monte-Carlo of individual nuclei
# ----------------------------------------------------------------------------
def decay(rng, log):
    log("\n[decay] Surviving fraction of 200,000 randomly decaying nuclei")
    mod = dict(bounds=[(0.0, 6.0)], log_in=[False], oracle=K.oracle_decay)
    ens, X, y, hist = active_learn(mod, rng, rounds=3, log=log)
    Z = np.linspace(0.05, 5.5, 800)[:, None]
    yn, _ = ens.predict(Z)
    lib = [("1", lambda Z: np.ones(len(Z))), ("x", lambda Z: Z[:, 0]),
           ("x^2", lambda Z: Z[:, 0] ** 2), ("sqrt(x)", lambda Z: np.sqrt(Z[:, 0]))]
    tfs = [("N", yn), ("ln N", np.log(np.clip(yn, 1e-4, None))), ("1/N", 1 / np.clip(yn, 1e-3, None))]
    raw = {"N": y, "ln N": np.log(np.clip(y, 1e-5, None)), "1/N": 1 / np.clip(y, 1e-3, None)}
    best = sparse_discover(Z, tfs, lib, thresholds=(5e-3, 2e-2, 5e-2, 1e-1), refit=(X, raw))
    named = {n: name_coefficient(v, 2e-2) for n, v in zip(best["names"], best["xi"]) if v != 0}
    log(f"    discovered: {best['equation']}  -> {named}")
    return dict(history=hist, equation=best["equation"], named=named, r2=best["r2"]), ens


# ----------------------------------------------------------------------------
# Experiment D: Age of the Universe
# ----------------------------------------------------------------------------
def cosmic_age(rng, log):
    log("\n[cosmic_age] Age of a flat LCDM universe vs H0 and Omega_m")
    mod = dict(bounds=[(50.0, 90.0), (0.1, 0.6)], log_in=[True, False],
               oracle=K.oracle_cosmic_age, y_tf=LOG10)
    ens, X, y, hist = active_learn(mod, rng, rounds=3, log=log)
    Z = sample_box(mod["bounds"], mod["log_in"], 3000, rng)
    mu, _ = ens.predict(encode(Z, mod["log_in"]))
    A = np.column_stack([np.log10(Z[:, 0])] + [Z[:, 1] ** p for p in range(5)])
    coef, *_ = np.linalg.lstsq(A, mu, rcond=None)
    pH = coef[0]
    log(f"    network: t0 ~ H0^{pH:.4f} * f(Omega_m)  ->  H0*t0 depends only on matter density")
    an = K.ANCHORS["age_universe_Gyr"]
    xa = np.array([[an["H0"], an["Om"]]])
    pred = 10 ** ens.predict(encode(xa, mod["log_in"]))[0][0]
    log(f"    predicted age at Planck parameters: {pred:.3f} Gyr (measured {an['value']} +/- {an['unc']})")
    # H0*t0 collapse curve
    Om = np.linspace(0.1, 0.6, 50)
    Ht = []
    for H in (55, 70, 85):
        t = 10 ** ens.predict(encode(np.column_stack([np.full(50, H), Om]), mod["log_in"]))[0]
        Ht.append((t * K.GYR * H * 1e3 / K.MPC).tolist())
    return dict(history=hist, H0_exponent=float(pH), age_pred=float(pred),
                collapse=dict(Om=Om.tolist(), Ht=Ht, H=[55, 70, 85])), ens


# ----------------------------------------------------------------------------
# Experiment E: biological time (empirical, real data)
# ----------------------------------------------------------------------------
def heart(rng, log):
    log("\n[heart] Biological time: heartbeat period vs body mass (real data, empirical)")
    Mk = np.array([h[1] for h in K.REAL_HEART])
    period = 60.0 / np.array([h[2] for h in K.REAL_HEART])
    A = np.column_stack([np.log10(Mk), np.ones(len(Mk))])
    coef, res, *_ = np.linalg.lstsq(A, np.log10(period), rcond=None)
    r = np.log10(period) - A @ coef
    se = np.sqrt(r.var(ddof=2) / np.sum((np.log10(Mk) - np.log10(Mk).mean()) ** 2))
    log(f"    period ~ M^{coef[0]:.3f} +/- {se:.3f}  (quarter-power scaling predicts 0.25)")
    return dict(exp=float(coef[0]), se=float(se), k=float(10 ** coef[1]),
                names=[h[0] for h in K.REAL_HEART], M=Mk.tolist(), period=period.tolist())


# ----------------------------------------------------------------------------
# Experiment F: the arrow of time (machine-learning the thermodynamic arrow)
# ----------------------------------------------------------------------------
def simulate_trap(n, rng, L=2.0, tau=2.0, steps=200, reverse=False, kT=1.0):
    """Overdamped bead in a harmonic trap (k=1, gamma=1) dragged distance L."""
    dt = tau / steps
    v = L / tau
    t = np.arange(steps + 1) * dt
    lam = (L - v * t) if reverse else v * t
    x = np.empty((n, steps + 1))
    x[:, 0] = lam[0] + rng.standard_normal(n) * np.sqrt(kT)
    for i in range(steps):
        x[:, i + 1] = x[:, i] - (x[:, i] - lam[i]) * dt + np.sqrt(2 * kT * dt) * rng.standard_normal(n)
    return x, lam


def work(x, lam):
    dl = np.diff(lam)
    xm = 0.5 * (x[:, 1:] + x[:, :-1])
    lm = 0.5 * (lam[1:] + lam[:-1])
    return np.sum((lm - xm) * dl, axis=1)   # dH/dlam = (lam - x) for k = 1


def arrow_of_time(rng, log, n=24000):
    log("\n[arrow] Can a network tell whether a movie of a jiggling bead runs forward?")
    xf, lam = simulate_trap(n, rng)
    xr, _ = simulate_trap(n, rng, reverse=True)
    xr_tr = xr[:, ::-1]            # play the reverse process backwards in time
    Wf, Wb = work(xf, lam), work(xr_tr, lam)
    sub = slice(0, None, 5)
    feats = lambda x: (x - lam)[:, sub]
    X = np.vstack([feats(xf), feats(xr_tr)]).astype(np.float32)
    yl = np.concatenate([np.ones(n), np.zeros(n)]).astype(np.float32)
    W = np.concatenate([Wf, Wb])
    perm = rng.permutation(2 * n)
    X, yl, W = X[perm], yl[perm], W[perm]
    ntr = int(0.8 * len(X))
    torch.manual_seed(0)
    net = nn.Sequential(nn.Linear(X.shape[1], 128), nn.SiLU(), nn.Linear(128, 64), nn.SiLU(),
                        nn.Linear(64, 1))
    opt = torch.optim.Adam(net.parameters(), 2e-3, weight_decay=1e-4)
    Xt, yt = torch.tensor(X[:ntr]), torch.tensor(yl[:ntr])
    lossf = nn.BCEWithLogitsLoss()
    for step in range(3000):
        idx = torch.randint(0, ntr, (512,))
        opt.zero_grad()
        loss = lossf(net(Xt[idx]).squeeze(-1), yt[idx])
        loss.backward()
        opt.step()
    with torch.no_grad():
        logit = net(torch.tensor(X[ntr:])).squeeze(-1).numpy()
    Wte, yte = W[ntr:], yl[ntr:]
    acc = float(((logit > 0) == (yte > 0.5)).mean())
    acc_opt = float(((Wte > 0) == (yte > 0.5)).mean())
    slope, icpt = np.polyfit(Wte, logit, 1)
    corr = float(np.corrcoef(Wte, logit)[0, 1])
    log(f"    network accuracy {acc:.3f} (Bayes-optimal using work: {acc_opt:.3f})")
    log(f"    learned log-odds = {slope:.3f} * W/kT + {icpt:.3f}   (Crooks/Feng-Crooks theory: 1.000 * W/kT + 0)")
    log(f"    correlation between network's internal 'arrow' and dissipated work: {corr:.3f}")
    # strength of the arrow vs dissipation: sweep the dragging speed
    sweep = []
    for L in (0.5, 1.0, 2.0, 3.0, 4.0):
        xf2, lam2 = simulate_trap(4000, rng, L=L)
        xr2, _ = simulate_trap(4000, rng, L=L, reverse=True)
        w1, w2 = work(xf2, lam2), work(xr2[:, ::-1], lam2)
        acc_b = 0.5 * (np.mean(1 / (1 + np.exp(-w1))) + np.mean(1 / (1 + np.exp(w2))))
        sweep.append(dict(L=L, mean_Wdiss=float(w1.mean()), acc=float(acc_b)))
    return dict(acc=acc, acc_opt=acc_opt, slope=float(slope), intercept=float(icpt), corr=corr,
                W=Wte[:3000].tolist(), logit=logit[:3000].tolist(), y=yte[:3000].tolist(),
                Wf=Wf[:5000].tolist(), Wb=Wb[:5000].tolist(), sweep=sweep)


# ----------------------------------------------------------------------------
# Experiment G: cross-domain search for NEW invariant relations
# ----------------------------------------------------------------------------
def invariant_search(modules, rng, log, max_n=3, max_terms=3):
    """Look for products prod t_k^{n_k} that do not depend on mass or size,
    using only the rules the system itself distilled. Each invariant is then
    re-tested against fresh oracle experiments (falsification)."""
    log("\n[invariants] Searching for combinations of learned time-scales that never change")
    keys = [k for k, m in modules.items() if "law" in m and "base" in m]
    Ms = 10 ** rng.uniform(0, 40, 64)
    rs = 10 ** rng.uniform(0, 20, 64)
    LT = {}
    for k in keys:
        LT[k] = np.log(eval_law(modules[k], modules[k]["base"](Ms, rs)))
    A = np.column_stack([np.log(Ms), np.log(rs), np.ones(64)])
    expo = {k: np.linalg.lstsq(A, LT[k], rcond=None)[0][:2] for k in keys}
    found = []
    seen = set()
    rng_n = range(-max_n, max_n + 1)
    for terms in range(2, max_terms + 1):
        for combo in itertools.combinations(keys, terms):
            for ns in itertools.product([n for n in rng_n if n != 0], repeat=terms):
                g = 0
                for n in ns:
                    g = gcd(g, abs(n))
                if g != 1 or ns[0] < 0:
                    continue
                e = sum(n * expo[k] for n, k in zip(ns, combo))
                if np.max(np.abs(e)) > 1e-6:
                    continue
                sig = tuple(sorted(zip(combo, ns)))
                # skip if a sub-combination is already invariant (not minimal)
                if any(set(f["keys"]) < set(combo) for f in found):
                    continue
                if sig in seen:
                    continue
                seen.add(sig)
                logv = sum(n * LT[k] for n, k in zip(ns, combo))
                power = int(sum(ns))  # invariant has units of s^power
                val = float(np.exp(logv.mean()))
                ratio = val / K.T_PLANCK ** power
                ident = identify_number(ratio, 1e-6)
                uses_hbar = any(k in ("hawking", "quantum_speed_limit") for k in combo)
                uses_G = any(k in ("hawking", "horizon_time", "free_fall") for k in combo)
                untested = any(modules[k]["status"] == "theory-untested" for k in combo)
                # falsification test with fresh oracle data
                M2 = 10 ** rng.uniform(5, 35, 40)
                r2 = 10 ** rng.uniform(2, 18, 40)
                lv = 0
                for n, k in zip(ns, combo):
                    lv = lv + n * np.log(modules[k]["oracle"](modules[k]["base"](M2, r2), rng))
                spread = float(np.std(lv))
                lhs = " * ".join(f"{modules[k]['symbol']}" + (f"^{n}" if n != 1 else "")
                                 for n, k in zip(ns, combo))
                rhs = (ident["expr"] if ident else f"{ratio:.5g}") + (
                    f" * t_P^{power}" if power not in (0, 1) else (" * t_P" if power == 1 else ""))
                found.append(dict(keys=list(combo), n=list(ns), relation=f"{lhs} = {rhs}",
                                  value_over_tP=ratio, identified=ident,
                                  bridges_quantum_gravity=bool(uses_hbar and (uses_G or "light_time" in combo)
                                                               and power != 0) or (uses_hbar and uses_G),
                                  relies_on_untested=untested,
                                  fresh_data_log_spread=spread,
                                  complexity=int(sum(abs(n) for n in ns))))
    found.sort(key=lambda f: (f["complexity"], len(f["keys"])))
    for f in found:
        tag = []
        if f["bridges_quantum_gravity"]:
            tag.append("quantum<->gravity")
        if f["relies_on_untested"]:
            tag.append("uses UNTESTED theory")
        log(f"    {f['relation']:<55s} spread on new data {f['fresh_data_log_spread']:.1e}  {' '.join(tag)}")
    return found
