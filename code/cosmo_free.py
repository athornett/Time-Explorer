"""Model-free cosmic expansion history and age of the Universe from real observations.

Suggested by a correspondent: instead of giving the network the LCDM model, feed it observations and let it
find the expansion history H(z) for itself, then compute the age of the Universe from that.

What the network is NOT told: any cosmological model (no matter, dark energy, Friedmann equation).
It learns a free, smooth function E(z) = H(z)/H0.

Minimal physical assumptions that remain (stated in every output):
  A1  The Universe is homogeneous and isotropic on large scales (FLRW) and light follows null paths,
      so comoving distance D_C(z) = c * integral_0^z dz'/H(z') and age = integral_0^inf dz/((1+z)H).
  A2  Space is flat (D_M = D_C).
  A3  Type Ia supernovae are standardisable candles of unknown absolute magnitude M (fitted).
  A4  BAO is a standard ruler of unknown length r_d (fitted) - no early-universe model.
  A5  Cosmic chronometers measure H(z) directly from differential ages of passive galaxies
      (relies on stellar-population models, BC03).
  A6  (CMB variants only) the CMB acoustic angle theta* measures the same ruler at z* = 1090, using
      the near-model-independent ratio r_d / r_* = 1.0184; beyond the data (z > 2.4) H grows as a
      single power law (1+z)^n with n learned from theta*.

Data (downloaded, public):
  Pantheon+ SNe Ia with full STAT+SYS covariance (Scolnic et al. 2022; Brout et al. 2022)
  DESI DR2 BAO (DESI Collaboration 2025)
  Cosmic chronometers, Moresco et al. compilation (BC03)
  Planck 2018: 100 theta* = 1.04110 +- 0.00031 (Planck Collaboration 2020, VI)
"""
import json
import os
import sys
import time

import numpy as np
import torch
import torch.nn as nn

torch.set_num_threads(1)   # the machine is shared; more threads thrash
torch.set_default_dtype(torch.float64)
HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "data_cosmo")
OUT = os.path.join(HERE, "results")
C_KMS = 299792.458
GYR = 977.792          # 1/H0 in Gyr when H0 in km/s/Mpc: t = 977.792/H0
MPC_GLY = 3.26156e-3   # 1 Mpc in billions of light years
ZSTAR, THETA, RD_OVER_RSTAR = 1089.9, 1.04110e-2, 1.0184
# measurement error 0.00031, plus 0.0005 (0.05%) systematic for this simplified distance calculation:
# with Planck's own LCDM parameters it gives 100 theta* = 1.04056, not 1.04110
THETA_ERR = np.hypot(0.00031, 0.0005) * 1e-2
ZMAX = 2.4             # edge of the data
Z_GAL = 14.32          # JADES-GS-z14-0 (Carniani et al. 2024), for the distance question


# ------------------------------------------------------------------------------- data
def load():
    d = np.genfromtxt(os.path.join(DATA, "PantheonPlusSH0ES.dat"), names=True, dtype=None, encoding=None)
    npy = os.path.join(DATA, "PantheonPlusSH0ES_STAT_SYS_cov.npy")
    if not os.path.exists(npy):   # one-off: parse the 33 MB text covariance and cache it
        txt = open(os.path.join(DATA, "PantheonPlusSH0ES_STAT_SYS.cov")).read().split()
        np.save(npy, np.array(txt[1:], dtype=float).reshape(len(d), len(d)))
    cov = np.load(npy)
    cc = np.loadtxt(os.path.join(DATA, "HzTable_MM_BC03.dat"), delimiter=",", usecols=(0, 1, 2))
    bm = [l.split() for l in open(os.path.join(DATA, "desi_dr2_bao_mean.txt")) if not l.startswith("#")]
    bao = dict(z=np.array([float(b[0]) for b in bm]), v=np.array([float(b[1]) for b in bm]),
               kind=[b[2] for b in bm], cov=np.loadtxt(os.path.join(DATA, "desi_dr2_bao_cov.txt")))
    return d, cov, cc, bao


def build_grid():
    z = np.concatenate([np.linspace(0, ZMAX, 601), np.geomspace(ZMAX, 1100, 400)[1:]])
    return z


def interp_matrix(zg, zq):
    """Linear-interpolation matrix W so that f(zq) = W @ f(zg)."""
    W = np.zeros((len(zq), len(zg)))
    idx = np.clip(np.searchsorted(zg, zq) - 1, 0, len(zg) - 2)
    t = (zq - zg[idx]) / (zg[idx + 1] - zg[idx])
    W[np.arange(len(zq)), idx] = 1 - t
    W[np.arange(len(zq)), idx + 1] = t
    return W


# ------------------------------------------------------------------------------- the learner
def add_scale_params(m):
    """Well-conditioned scale parameters. The data constrain combinations, so fit those:
    script_M = M + 5 log10(c/H0) + 25 (SN Hubble-flow intercept), beta = r_d H0 / c (BAO), log H0.
    Then M and r_d follow; H0 itself is set only by cosmic chronometers (and Cepheids if used)."""
    m.logH0 = nn.Parameter(torch.tensor(np.log(70.0)))
    m.scriptM = nn.Parameter(torch.tensor(-19.3 + 5 * np.log10(C_KMS / 70.0) + 25))
    m.beta = nn.Parameter(torch.tensor(147.0 * 70.0 / C_KMS))
    type(m).H0 = property(lambda self: torch.exp(self.logH0))
    type(m).M = property(lambda self: self.scriptM - 5 * torch.log10(C_KMS / self.H0) - 25)
    type(m).rd = property(lambda self: self.beta * C_KMS / self.H0)


class FreeExpansion(nn.Module):
    """E(z) = H(z)/H0, free-form inside the data (z <= 2.4), power law (1+z)^n beyond."""

    def __init__(self, width=32, seed=0):
        super().__init__()
        g = torch.Generator().manual_seed(seed)
        self.f = nn.Sequential(nn.Linear(1, width), nn.Tanh(), nn.Linear(width, width), nn.Tanh(),
                               nn.Linear(width, 1))
        for m in self.f:
            if isinstance(m, nn.Linear):
                nn.init.normal_(m.weight, 0, 1 / np.sqrt(m.in_features), generator=g)
                nn.init.zeros_(m.bias)
        self.a = nn.Parameter(torch.tensor(1.0))
        self.n_raw = nn.Parameter(torch.tensor(0.0))      # n = 1 + 0.5*exp(n_raw): starts at 1.5
        add_scale_params(self)

    def n(self):
        return 1 + 0.5 * torch.exp(self.n_raw)

    def logE(self, z):
        s = torch.log1p(torch.clamp(z, max=ZMAX)).unsqueeze(1)
        s0 = torch.zeros(1, 1)
        inside = self.a * s[:, 0] + (self.f(s) - self.f(s0))[:, 0]
        # Beyond the data: E^2 = A (1+z)^(2n) + Omega_r (1+z)^4. Radiation density is measured (CMB temperature
        # 2.7255 K + three neutrino species: Omega_r h^2 = 4.18e-5), not a model; A is fixed by continuity at ZMAX
        # and the exponent n is learned. n = 1.5 would mean matter-like.
        orad = 4.18e-5 / (self.H0 / 100) ** 2
        sm = torch.tensor([[np.log1p(ZMAX)]])
        Emax2 = torch.exp(2 * (self.a * sm[:, 0] + (self.f(sm) - self.f(s0))[:, 0]))[0]
        A = Emax2 - orad * (1 + ZMAX) ** 4
        x = (1 + z) / (1 + ZMAX)
        tail = 0.5 * torch.log(A * x ** (2 * self.n()) + orad * (1 + z) ** 4)
        return torch.where(z > ZMAX, tail, inside)


class LCDM(nn.Module):
    """Comparison only: flat LCDM with radiation (the model this experiment leaves out)."""

    def __init__(self):
        super().__init__()
        self.om_raw = nn.Parameter(torch.tensor(-0.8))
        add_scale_params(self)

    def om(self):
        return torch.sigmoid(self.om_raw)

    def n(self):
        return torch.tensor(1.5)

    def logE(self, z):
        orad = 4.18e-5 / (self.H0 / 100) ** 2
        om = self.om()
        return 0.5 * torch.log(orad * (1 + z) ** 4 + om * (1 + z) ** 3 + (1 - om - orad))


# ------------------------------------------------------------------------------- likelihood
class Problem:
    def __init__(self, variant, d, cov, cc, bao, zg):
        self.variant = variant
        self.use_cmb = "cmb" in variant
        self.use_ladder = "ladder" in variant
        hf = (d["zHD"] > 0.01) & (d["IS_CALIBRATOR"] == 0)
        cal = (d["IS_CALIBRATOR"] == 1) if self.use_ladder else np.zeros(len(d), bool)
        sel = hf | cal
        self.sel = sel
        self.cal = torch.tensor(cal[sel])
        self.ceph = torch.tensor(d["CEPH_DIST"][sel])
        self.mobs = d["m_b_corr"][sel]
        self.zhel = torch.tensor(d["zHEL"][sel])
        C = cov[np.ix_(sel, sel)]
        self.L = np.linalg.cholesky(C)
        self.Cinv = torch.tensor(np.linalg.inv(C))
        self.zg = torch.tensor(zg)
        self.Wsn = torch.tensor(interp_matrix(zg, np.where(cal[sel], 0.0, d["zHD"][sel])))
        self.cc = cc
        self.Wcc = torch.tensor(interp_matrix(zg, cc[:, 0]))
        self.bao = bao
        self.Wbao = torch.tensor(interp_matrix(zg, bao["z"]))
        self.baoCinv = torch.tensor(np.linalg.inv(bao["cov"]))
        self.Wstar = torch.tensor(interp_matrix(zg, np.array([ZSTAR])))
        self.ins = self.zg <= ZMAX + 1e-12
        # smoothness scale from a reference curve (so the penalty costs ~1 chi2 unit for LCDM-like curvature)
        s = np.log1p(zg[zg <= ZMAX])
        ref = 0.5 * np.log(0.3 * np.exp(3 * s) + 0.7)
        self.ds = s[1] - s[0]
        self.smooth_w = 1.0 / np.mean(np.diff(ref, 2) ** 2 / self.ds ** 4)

    def realisation(self, rng, perturb):
        """Parametric bootstrap: one random draw of every data set from its own covariance."""
        mobs = self.mobs + (self.L @ rng.standard_normal(len(self.mobs)) if perturb else 0)
        hz = self.cc[:, 1] + (rng.standard_normal(len(self.cc)) * self.cc[:, 2] if perturb else 0)
        bv = self.bao["v"] + (np.linalg.cholesky(self.bao["cov"]) @ rng.standard_normal(len(self.bao["v"]))
                              if perturb else 0)
        th = THETA + (rng.standard_normal() * THETA_ERR if perturb else 0)
        return dict(m=torch.tensor(mobs), hz=torch.tensor(hz), bao=torch.tensor(bv), theta=th)

    def integrals(self, model):
        logE = model.logE(self.zg)
        E = torch.exp(logE)
        invE = 1 / E
        dz = self.zg[1:] - self.zg[:-1]
        I = torch.cat([torch.zeros(1), torch.cumsum(0.5 * (invE[1:] + invE[:-1]) * dz, 0)])
        return logE, E, I

    def chi2(self, model, data):
        logE, E, I = self.integrals(model)
        H0 = model.H0
        DH0 = C_KMS / H0                                    # Hubble distance, Mpc
        # supernovae
        Dm = DH0 * (self.Wsn @ I)
        mu = 5 * torch.log10(torch.clamp((1 + self.zhel) * Dm, min=1e-6)) + 25
        mu = torch.where(self.cal, self.ceph, mu)
        r = data["m"] - (mu + model.M)
        c_sn = r @ self.Cinv @ r
        # cosmic chronometers
        c_cc = (((H0 * (self.Wcc @ E) - data["hz"]) / torch.tensor(self.cc[:, 2])) ** 2).sum()
        # BAO, ruler length r_d free
        DM = DH0 * (self.Wbao @ I) / model.rd
        DHz = DH0 / (self.Wbao @ E) / model.rd
        zb = torch.tensor(self.bao["z"])
        pred = []
        for i, k in enumerate(self.bao["kind"]):
            if k == "DM_over_rs":
                pred.append(DM[i])
            elif k == "DH_over_rs":
                pred.append(DHz[i])
            else:
                pred.append((zb[i] * DM[i] ** 2 * DHz[i]) ** (1 / 3))
        rb = data["bao"] - torch.stack(pred)
        c_bao = rb @ self.baoCinv @ rb
        out = dict(sn=c_sn, cc=c_cc, bao=c_bao)
        if self.use_cmb:
            Dstar = DH0 * (self.Wstar @ I)[0]
            th = (model.rd / RD_OVER_RSTAR) / Dstar
            out["cmb"] = ((th - data["theta"]) / THETA_ERR) ** 2
        if isinstance(model, FreeExpansion):
            le = logE[self.ins]
            d2 = (le[2:] - 2 * le[1:-1] + le[:-2]) / self.ds ** 2
            out["smooth"] = self.smooth_w * (d2 ** 2).mean()
        return out


def _run(prob, model, data, params, steps, lr, skip=()):
    opt = torch.optim.Adam(params, lr=lr)
    sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, steps)
    for _ in range(steps):
        opt.zero_grad()
        c = prob.chi2(model, data)
        loss = sum(v for k, v in c.items() if k not in skip)
        loss.backward()
        opt.step()
        sched.step()


def fit(prob, model, data, steps=2500, lr=2e-2):
    """Staged fit. The CMB angle is so precise that switching it on from the start swamps everything
    else, so: (1) learn the shape from the late-Universe data, (2) fit only the early-Universe exponent n
    to the CMB, (3) refine everything jointly at a lower learning rate."""
    if not prob.use_cmb:
        _run(prob, model, data, list(model.parameters()), steps, lr)
    else:
        _run(prob, model, data, list(model.parameters()), int(steps * 0.6), lr, skip=("cmb",))
        if hasattr(model, "n_raw"):
            _run(prob, model, data, [model.n_raw], 300, 5e-2)
        _run(prob, model, data, list(model.parameters()), int(steps * 0.4), lr / 5)
    with torch.no_grad():
        c = prob.chi2(model, data)
    return {k: float(v) for k, v in c.items()}


# ------------------------------------------------------------------------------- derived quantities
def derived(prob, model):
    with torch.no_grad():
        zg = prob.zg.numpy()
        logE = model.logE(prob.zg).numpy()
        E = np.exp(logE)
        H0 = float(model.H0)
        n = float(model.n())
        ins = zg <= ZMAX + 1e-12
        zi, Ei = zg[ins], E[ins]
        f = 1 / ((1 + zi) * Ei)
        t_data = np.trapezoid(f, zi) * GYR / H0                    # time since z = 2.4
        t_early = {k: GYR / H0 / (nn_ * Ei[-1]) for k, nn_ in [("n_fit", n), ("matter", 1.5), ("radiation", 2.0)]}
        # deceleration parameter q = dlnE/dln(1+z) - 1 on the data range
        s = np.log1p(zi)
        q = np.gradient(logE[ins], s) - 1
        zt = float(zi[np.argmax(q > 0)]) if (q > 0).any() and q[0] < 0 else float("nan")
        # distances to the most distant known galaxy (needs the tail, i.e. n)
        zz = np.linspace(0, Z_GAL, 4000)
        Ez = np.exp(model.logE(torch.tensor(zz)).numpy())
        lookback = np.trapezoid(1 / ((1 + zz) * Ez), zz) * GYR / H0
        dc = np.trapezoid(1 / Ez, zz) * C_KMS / H0 * MPC_GLY
        age_full = (np.trapezoid(1 / ((1 + zg) * E), zg) + 1 / (n * E[-1])) * GYR / H0
        if isinstance(model, FreeExpansion):
            t_early["n_fit"] = age_full - t_data              # radiation-aware tail, integrated numerically
        return dict(H0=H0, n=n, age_full=float(age_full), M=float(model.M), rd=float(model.rd), t_data=float(t_data),
                    age_nfit=float(t_data + t_early["n_fit"]), age_matter=float(t_data + t_early["matter"]),
                    age_radiation=float(t_data + t_early["radiation"]), z_transition=zt,
                    E=Ei.tolist(), q=q.tolist(), gal_lookback=float(lookback), gal_dc_gly=float(dc),
                    gal_light_travel_gly=float(lookback))


def sindy_E2(zi, E):
    """Which simple law describes the learned E^2(z)? Library (1+z)^k, k = 0..4."""
    sys.path.insert(0, HERE)
    from learner import stlsq
    x = 1 + np.asarray(zi)
    Theta = np.column_stack([x ** k for k in range(5)])
    y = np.asarray(E) ** 2
    best = None
    for th in (0.02, 0.05, 0.1, 0.2):
        xi = stlsq(Theta, y, th)
        r = y - Theta @ xi
        rms = float(np.sqrt(np.mean(r ** 2)))
        cand = dict(thresh=th, xi=xi.tolist(), rms=rms, nterms=int((xi != 0).sum()))
        if best is None or (cand["nterms"] < best["nterms"] and rms < 2 * best["rms"] + 2e-3):
            best = cand
    return best


# ------------------------------------------------------------------------------- main
VARIANTS = {
    "late": "SNe (shape) + cosmic chronometers + BAO (ruler free); no CMB, no distance ladder",
    "late+cmb": "as 'late' + CMB acoustic angle (teaches the network about z > 2.4)",
    "ladder+cmb": "as 'late+cmb' + Cepheid-calibrated supernovae (SH0ES distance ladder)",
}


def main(n_members=12, steps=2500, only=None):
    t0 = time.time()
    d, cov, cc, bao = load()
    zg = build_grid()
    res = dict(assumptions=__doc__, variants={}, data=dict(
        n_sn=int(((d["zHD"] > 0.01) & (d["IS_CALIBRATOR"] == 0)).sum()), n_cal=int((d["IS_CALIBRATOR"] == 1).sum()),
        n_cc=len(cc), n_bao=len(bao["v"]), zmax_sn=float(d["zHD"].max())))
    for v, desc in VARIANTS.items():
        if only and v != only:
            continue
        prob = Problem(v, d, cov, cc, bao, zg)
        members = []
        for i in range(n_members):
            rng = np.random.default_rng(1000 + i)
            data = prob.realisation(rng, perturb=(i > 0))   # member 0 = the real data, others = resampled
            torch.manual_seed(i)
            m = FreeExpansion(seed=i)
            chi = fit(prob, m, data, steps)
            dd = derived(prob, m)
            dd["chi2"] = chi
            dd["sindy"] = sindy_E2(zg[zg <= ZMAX + 1e-12], dd["E"])
            members.append(dd)
            print(f"[{v}] member {i}: H0={dd['H0']:.2f} n={dd['n']:.3f} age(nfit)={dd['age_nfit']:.3f} "
                  f"age(matter)={dd['age_matter']:.3f} t_data={dd['t_data']:.3f} zt={dd['z_transition']:.2f} "
                  f"chi2={ {k: round(x, 1) for k, x in chi.items()} } ({time.time() - t0:.0f}s)", flush=True)
        # LCDM comparison on the real data
        lc = LCDM()
        chi_l = fit(prob, lc, prob.realisation(None, False), steps)
        dl = derived(prob, lc)
        dl.update(chi2=chi_l, om=float(lc.om()))
        print(f"[{v}] LCDM: H0={dl['H0']:.2f} Om={dl['om']:.3f} age={dl['age_full']:.3f} chi2={chi_l}", flush=True)
        res["variants"][v] = dict(description=desc, members=members, lcdm=dl)
    res["z_grid_inside"] = zg[zg <= ZMAX + 1e-12].tolist()
    res["cc"] = cc.tolist()
    res["runtime_s"] = time.time() - t0
    json.dump(res, open(os.path.join(OUT, f"cosmo_free_{only or 'all'}.json"), "w"), indent=1)
    print(f"done in {time.time() - t0:.0f}s")


if __name__ == "__main__":
    main(int(sys.argv[1]) if len(sys.argv) > 1 else 12, int(sys.argv[2]) if len(sys.argv) > 2 else 2500,
         sys.argv[3] if len(sys.argv) > 3 else None)
