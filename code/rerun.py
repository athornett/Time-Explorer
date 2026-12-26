"""Re-run selected experiments and merge them into results/ (keeps the rest).
Usage: python rerun.py dilation decay"""
import json
import os
import sys

import numpy as np

import experiments as E
import run

names = sys.argv[1:]
R = json.load(open(os.path.join(run.OUT, "results.json")))
old_log = open(os.path.join(run.OUT, "run_log.txt"), encoding="utf-8").read().split("\n")
tags = {"kepler": "[kepler_real]", "dilation": "[clock_rate]", "decay": "[decay]", "arrow": "[arrow]", "cosmic": "[cosmic_age]"}
rng = np.random.default_rng(7)
for k, v in R["power"].items():  # restore distilled laws for the invariant search
    if v["distill"].get("ok"):
        kk = v["distill"]["k"]
        if v.get("identified"):
            kk = v["identified"]["value"] * kk / v["prefactor"]
        E.POWER_MODULES[k]["law"] = (kk, [float(eval(str(e))) for e in v["exps"]])
tags["invariants"] = "[invariants]"
for n in names:
    run.LOG.clear()
    if n == "invariants":
        R[n] = E.invariant_search(E.POWER_MODULES, rng, run.log)
        new = [l for l in run.LOG if l != ""]
        i = next(k for k, l in enumerate(old_log) if l.startswith(tags[n]))
        j = next(k for k in range(i + 1, len(old_log)) if old_log[k].startswith("Total"))
        old_log[i:j] = new + [""]
        continue
    out = getattr(E, {"kepler": "kepler_real", "dilation": "dilation", "decay": "decay", "arrow": "arrow_of_time",
                      "cosmic": "cosmic_age"}[n])(rng, run.log)
    R[n] = out[0] if isinstance(out, tuple) else out
    new = [l for l in run.LOG if l != ""]
    i = next(k for k, l in enumerate(old_log) if l.startswith(tags[n]))
    j = next((k for k in range(i + 1, len(old_log)) if old_log[k].startswith("[")
              or old_log[k].startswith("Total")), len(old_log))
    while j > i and old_log[j - 1] == "":
        j -= 1
    old_log[i:j] = new
run.make_figures(R)
json.dump(R, open(os.path.join(run.OUT, "results.json"), "w"), indent=1, default=str)
open(os.path.join(run.OUT, "run_log.txt"), "w", encoding="utf-8").write("\n".join(old_log))
print("merged", names)
