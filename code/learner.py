"""
Self-learning core:
  * Ensemble of small neural networks (uncertainty = disagreement).
  * Curiosity-driven active learning: the system chooses its own next
    "experiments" where the ensemble disagrees most, queries the oracle,
    retrains, and repeats until it is confident.
  * Symbolic distillation: turn what the network learned into an explicit,
    human-readable rule (power law or sparse equation), then identify the
    constant in terms of G, c, hbar and simple numbers like pi.
"""
import itertools
from fractions import Fraction

import numpy as np
import torch
import torch.nn as nn

from knowledge import DIM, G, C, HBAR

torch.set_num_threads(2)


# ----------------------------------------------------------------------------
# Neural ensemble
# ----------------------------------------------------------------------------
class MLP(nn.Module):
    def __init__(self, d_in, width=64, depth=3):
        super().__init__()
        layers, d = [], d_in
        for _ in range(depth):
            layers += [nn.Linear(d, width), nn.SiLU()]
            d = width
        layers += [nn.Linear(d, 1)]
        self.net = nn.Sequential(*layers)

    def forward(self, x):
        return self.net(x).squeeze(-1)


class Scaler:
    def fit(self, a):
        self.mu, self.sd = a.mean(0), a.std(0) + 1e-12
        return self

    def tf(self, a):
        return (a - self.mu) / self.sd

    def inv(self, a):
        return a * self.sd + self.mu


class Ensemble:
    """n MLPs trained in parallel as one batched model (weights [n, in, out]).
    Each member sees its own bootstrap resample, so members disagree where
    data are thin - that disagreement drives curiosity."""

    def __init__(self, d_in, n=5, width=48, depth=3, seed=0):
        g = torch.Generator().manual_seed(seed)
        dims = [d_in] + [width] * depth + [1]
        self.W, self.b = [], []
        for i, o in zip(dims[:-1], dims[1:]):
            w = torch.randn(n, i, o, generator=g) * np.sqrt(2.0 / i)
            self.W.append(w.requires_grad_())
            self.b.append(torch.zeros(n, 1, o, requires_grad=True))
        self.n, self.d_in = n, d_in

    def _fwd(self, x):  # x: [n, B, d]
        for k, (w, b) in enumerate(zip(self.W, self.b)):
            x = torch.baddbmm(b, x, w)
            if k < len(self.W) - 1:
                x = torch.nn.functional.silu(x)
        return x.squeeze(-1)

    def fit(self, X, y, steps=1500, lr=6e-3):
        self.xs = Scaler().fit(X)
        self.ys = Scaler().fit(y)
        Xt = torch.tensor(self.xs.tf(X), dtype=torch.float32)
        yt = torch.tensor(self.ys.tf(y), dtype=torch.float32)
        idx = torch.randint(0, len(X), (self.n, len(X)))
        Xb, yb = Xt[idx], yt[idx]
        params = self.W + self.b
        opt = torch.optim.Adam(params, lr=lr)
        sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, steps)
        for _ in range(steps):
            opt.zero_grad()
            loss = ((self._fwd(Xb) - yb) ** 2).mean()
            loss.backward()
            opt.step()
            sched.step()
        return self

    @torch.no_grad()
    def predict(self, X):
        Xt = torch.tensor(self.xs.tf(X), dtype=torch.float32)
        P = self._fwd(Xt.unsqueeze(0).expand(self.n, -1, -1)).numpy().astype(np.float64)
        P = self.ys.inv(P)
        return P.mean(0), P.std(0)


# ----------------------------------------------------------------------------
# Feature maps: how a module's raw inputs/outputs are shown to the network
# ----------------------------------------------------------------------------
def encode(X, log_mask):
    Z = X.astype(np.float64).copy()
    for j, lg in enumerate(log_mask):
        if lg:
            Z[:, j] = np.log10(Z[:, j])
    return Z


def sample_box(bounds, log_mask, n, rng):
    cols = []
    for (lo, hi), lg in zip(bounds, log_mask):
        if lg:
            cols.append(10 ** rng.uniform(np.log10(lo), np.log10(hi), n))
        else:
            cols.append(rng.uniform(lo, hi, n))
    return np.stack(cols, 1)


# ----------------------------------------------------------------------------
# Curiosity-driven active learning
# ----------------------------------------------------------------------------
def active_learn(module, rng, n_init=48, per_round=48, rounds=5, steps=700,
                 log=print, strategy="curious"):
    bounds, log_mask = module["bounds"], module["log_in"]
    valid = module.get("valid", lambda X: np.ones(len(X), bool))
    ytf = module.get("y_tf", lambda y: y)

    def draw(n):
        out = np.zeros((0, len(bounds)))
        while len(out) < n:
            Xc = sample_box(bounds, log_mask, 4 * n, rng)
            out = np.vstack([out, Xc[valid(Xc)]])
        return out[:n]

    X = draw(n_init)
    y = module["oracle"](X, rng)
    Xtest = draw(600)
    ytest = module["oracle"](Xtest, rng)
    history = []
    for r in range(rounds + 1):
        ens = Ensemble(len(bounds), seed=r).fit(encode(X, log_mask), ytf(y), steps=steps)
        mu, _ = ens.predict(encode(Xtest, log_mask))
        rmse = float(np.sqrt(np.mean((mu - ytf(ytest)) ** 2)) / (np.std(ytf(ytest)) + 1e-30))
        history.append(dict(round=r, n=len(X), nrmse=rmse))
        log(f"    round {r}: {len(X):4d} experiments, normalised test error {rmse:.2e}")
        if r == rounds:
            break
        # curiosity: query where ensemble members disagree the most
        pool = draw(3000)
        if strategy == "curious":
            _, sd = ens.predict(encode(pool, log_mask))
            # top disagreement, but spread out: take best from random chunks
            chunks = np.array_split(rng.permutation(len(pool)), per_round)
            pick = pool[[c[np.argmax(sd[c])] for c in chunks]]
        else:
            pick = pool[:per_round]
        X = np.vstack([X, pick])
        y = np.concatenate([y, module["oracle"](pick, rng)])
    return ens, X, y, history


# ----------------------------------------------------------------------------
# Symbolic distillation
# ----------------------------------------------------------------------------
def rationalize(x, max_den=6, tol=0.02):
    f = Fraction(x).limit_denominator(max_den)
    return (f, abs(float(f) - x) < tol)


def distill_power_law(ens, module, X_data, y_data, rng):
    """Network -> monomial y = k * prod x_i^p_i (fit in log space on network
    predictions), exponents rationalised, k refit on raw data."""
    bounds, log_mask = module["bounds"], module["log_in"]
    Xs = sample_box(bounds, log_mask, 3000, rng)
    mu, _ = ens.predict(encode(Xs, log_mask))      # network output = log10 y
    A = np.column_stack([np.log10(Xs), np.ones(len(Xs))])
    coef, *_ = np.linalg.lstsq(A, mu, rcond=None)
    resid = mu - A @ coef
    r2 = 1 - resid.var() / mu.var()
    exps_raw = coef[:-1]
    exps = []
    for e in exps_raw:
        f, ok = rationalize(e)
        exps.append(f if ok else None)
    if any(e is None for e in exps):
        return dict(ok=False, exps_raw=exps_raw.tolist(), r2=float(r2))
    # refit constant on raw data with structure fixed
    pred_shape = np.prod([X_data[:, i] ** float(p) for i, p in enumerate(exps)], axis=0)
    logk = np.log(y_data / pred_shape)
    k = float(np.exp(np.mean(logk)))
    k_se = float(np.std(logk) / np.sqrt(len(logk)))
    return dict(ok=True, exps_raw=exps_raw.tolist(), exps=exps, k=k, k_rel_se=k_se,
                r2_network_vs_powerlaw=float(r2))


def solve_constants(exps, in_dims, out_dim=np.array([0, 0, 1])):
    """Find G^a c^b hbar^d with the dimensions the constant must have."""
    need = out_dim - sum(float(p) * np.array(d) for p, d in zip(exps, in_dims))
    A = np.column_stack([DIM["G"], DIM["c"], DIM["hbar"]]).astype(float)
    sol = np.linalg.solve(A, need)
    sol = [Fraction(s).limit_denominator(4) for s in sol]
    val = G ** float(sol[0]) * C ** float(sol[1]) * HBAR ** float(sol[2])
    return sol, val


_PI_EXPS = np.arange(-2, 4.5, 0.5)
_TWO = np.arange(-12, 12.5, 0.5)
_THREE = np.arange(-3, 3.5, 0.5)
_FIVE = np.arange(-2, 2.5, 1)
_grid = np.array(list(itertools.product(_TWO, _THREE, _FIVE, _PI_EXPS)))
_vals = (_grid[:, 0] * np.log(2) + _grid[:, 1] * np.log(3) + _grid[:, 2] * np.log(5)
         + _grid[:, 3] * np.log(np.pi))
_cplx = np.abs(_grid).sum(1) + 0.5 * (np.abs(_grid) % 1 > 0).sum(1)


def identify_number(x, rel_tol):
    """Simplest 2^a 3^b 5^c pi^d matching x within rel_tol."""
    if x <= 0:
        return None
    hit = np.abs(_vals - np.log(x)) < rel_tol
    if not hit.any():
        return None
    i = np.where(hit)[0][np.argmin(_cplx[hit])]
    a, b, c5, d = _grid[i]
    parts = []
    for base, e in (("2", a), ("3", b), ("5", c5), ("pi", d)):
        if e == 0:
            continue
        parts.append(base if e == 1 else f"{base}^{Fraction(e)}")
    expr = " * ".join(parts) if parts else "1"
    return dict(expr=expr, value=float(np.exp(_vals[i])), rel_err=float(abs(np.exp(_vals[i]) / x - 1)))


def fmt_monomial(names, exps):
    out = []
    for n, p in zip(names, exps):
        if p == 0:
            continue
        out.append(n if p == 1 else f"{n}^{p}")
    return " ".join(out)


# ---- Sparse equation discovery (SINDy-style) for non-power laws ------------
def stlsq(Theta, y, thresh, iters=12):
    xi, *_ = np.linalg.lstsq(Theta, y, rcond=None)
    for _ in range(iters):
        small = np.abs(xi) < thresh
        xi[small] = 0
        big = ~small
        if big.sum() == 0:
            break
        xi[big], *_ = np.linalg.lstsq(Theta[:, big], y, rcond=None)
    return xi


def sparse_discover(Z, target_tfs, library, thresholds=(1e-3, 1e-2, 3e-2, 1e-1), refit=None):
    """Try each output transform; return simplest accurate equation."""
    names = [n for n, _ in library]
    Theta = np.column_stack([f(Z) for _, f in library])
    cands = []
    for tname, ty in target_tfs:
        for th in thresholds:
            xi = stlsq(Theta, ty, th)
            pred = Theta @ xi
            r2 = 1 - np.var(ty - pred) / np.var(ty)
            nterms = int((xi != 0).sum())
            cands.append(dict(target=tname, xi=xi, r2=float(r2), nterms=nterms))
    # Pareto choice: simplest equation within a whisker of the best fit
    best_r2 = max(c["r2"] for c in cands)
    good = [c for c in cands if c["r2"] > best_r2 - 5e-4 and c["nterms"] > 0]
    best = min(good, key=lambda c: (c["nterms"], -c["r2"]))
    if refit is not None:  # structure from the network, coefficients from raw data
        Zr, targets_raw = refit
        Th = np.column_stack([f(Zr) for _, f in library])
        sup = best["xi"] != 0
        tr = targets_raw[best["target"]]
        xi = np.zeros_like(best["xi"])
        xi[sup], *_ = np.linalg.lstsq(Th[:, sup], tr, rcond=None)
        best["xi_network"] = best["xi"]
        best["xi"] = xi
        best["r2_raw"] = float(1 - np.var(tr - Th @ xi) / np.var(tr))
    terms = [f"{v:+.5f}*{n}" if n != "1" else f"{v:+.5f}" for v, n in zip(best["xi"], names) if v != 0]
    best["equation"] = f"{best['target']} = " + " ".join(terms)
    best["names"] = names
    return best


SPECIAL = {"1": 1.0, "2": 2.0, "1/2": 0.5, "ln2": np.log(2), "pi": np.pi, "1/3": 1 / 3,
           "3/2": 1.5, "1/4": 0.25, "3": 3.0, "4": 4.0}


def name_coefficient(v, tol=3e-3):
    for name, s in SPECIAL.items():
        for sign in (1, -1):
            if abs(v - sign * s) < tol * max(1, abs(s)):
                return ("-" if sign < 0 else "+") + name
    return None
