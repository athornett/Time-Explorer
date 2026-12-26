# Time Explorer

Self-learning neural networks that study validated knowledge about time and search for the rules underneath.

    python run.py                 # all experiments -> results/ (results.json, run_log.txt, figures/)
    python rerun.py dilation ...  # re-run chosen experiments and merge (kepler, dilation, decay, cosmic, arrow, invariants)
    python report.py              # Word reports -> ../reports/

- knowledge.py   - sourced facts (with evidence status), constants, real datasets, simulators of validated laws
- learner.py     - batched neural ensemble, curiosity-driven active learning, symbolic distillation, constant identification
- experiments.py - Kepler from real orbits, clock-rate law, decay, cosmic age, biological time, arrow of time, invariant search

## Cosmology without a model (follow-up experiment)

    python cosmo_free.py 10 1800 late        # also: late+cmb, ladder+cmb  -> results/cosmo_free_<variant>.json
    python cosmo_report.py                   # figures 11-13, cosmo_summary.json, ../reports/Time_Explorer_Cosmology_Without_A_Model.docx
    python export_models.py                  # trained networks -> ../cpp/model_data.h for the Windows program

- cosmo_free.py     - H(z) learned as a free neural curve from Pantheon+ SNe, DESI DR2 BAO, cosmic chronometers,
                      optionally the Planck CMB angle and SH0ES Cepheids; no Lambda-CDM. Bootstrap ensemble of 10.
- cosmo_report.py   - ensemble summary, figures and the Word report.
- export_models.py  - re-fits the best (real-data) network per variant, checks it matches the run, writes C++ headers.

The data files go in ../data_cosmo/ (see DATA_SOURCES.txt there). Runs are single-threaded, float64.

## Versions and releases

Releases are numbered v001, v002, ... and dated (../VERSION.json, history in ../CHANGELOG.md).

    python release.py "what changed" ["another change" ...]

raises the number, regenerates the reports (their header shows the version), rebuilds TimeExplorer.exe with the
version built in and runs its selftest, then writes ../releases/Time_Explorer_vNNN_YYYY-MM-DD.zip with a
CHANGELOG.md and a SHA-256 MANIFEST.txt. If any step fails the number is rolled back.
