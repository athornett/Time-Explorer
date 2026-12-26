# Time Explorer

> [!WARNING]
> **Experimental machine-learning project.** Time Explorer's neural networks teach themselves from a limited set of facts and observations, then try to find the rules behind them. Their results are approximations that can be imprecise or wrong. They are **not an authoritative account of what science knows about time**, and they are not new measurements. Where they agree with established physics, that is a check on the method. Where they disagree, the likeliest cause is a limitation of the method or the data. For anything important, rely on established physics and the peer-reviewed literature. See [DISCLAIMER.txt](DISCLAIMER.txt).

An experiment in which self-learning neural networks study scientifically validated knowledge about **time** and search for the rules underneath it: orbital periods, clock rates in gravity and motion, radioactive decay, the age of the Universe, biological time and the arrow of time.

A follow-up experiment, **cosmology without a model**, lets the network learn the expansion history of the Universe straight from observations (Pantheon+ supernovae, DESI DR2 BAO, cosmic chronometers, optionally the Planck CMB acoustic angle and SH0ES Cepheids), without assuming ΛCDM, and asks what age of the Universe comes out.

![Time Explorer window: age of the Universe](program/screenshots/1_age.png)

## Download

**[Latest release: v007 (2026-12-26)](https://github.com/athornett/Time-Explorer/releases/latest)**: Windows program, Word reports, results, code and data in one ZIP.

- `program/TimeExplorer.exe`: Windows program with a window and charts that runs the trained models (C++, no install). Double-click it. If SmartScreen warns about an unsigned program, choose "More info", then "Run anyway".
- `program/TimeExplorerCLI.exe`: the same calculations from a command prompt (`TimeExplorerCLI.exe selftest`, `age`, `z 14.32`, `csv`).

**New: it makes its own films.** Press "Make a film..." for a narrated film (.mp4, with subtitles): a tour of the program, its results, or both, about 2, 5, 10 or 15 minutes long. Two synthesised voices, a woman and a man, take turns. Everything is made on your computer, with the voices of Windows 10 or 11. The voices sometimes stress a word wrongly.

## Headline results (median of 10 networks, 16–84% range)

These numbers are experimental outputs of the networks, not measurements; compare with the Planck ΛCDM value below.

```
late-Universe data only : H0 66.4 (65.8-68.6); data fix only the last 11.2 Gyr; age 13.95 if early Universe matter-like
+ CMB acoustic angle    : H0 67.2 (66.4-69.3); age 13.90 (13.42-14.06) Gyr; network learned n = 1.495 (matter = 1.5)
+ Cepheid ladder        : H0 71.5 (70.9-72.5); age 12.98 (12.86-13.11) Gyr - the Hubble tension
Planck LCDM: 13.787 +/- 0.020 Gyr.  JADES-GS-z14-0 (z = 14.32): light travel 13.5 Gyr, now 34.1 Gly away.
```

## What is in this repository

| Folder | Contents |
|---|---|
| `program/` | Windows programs, their C++ source (`program/source`, model weights in `model_data.h`) and screenshots of every page |
| `code/` | Python source: neural ensembles, curiosity-driven learning, symbolic distillation, cosmology fit, reports, release script; `code/README.md` explains how to re-run everything |
| `results/` | all numerical results (JSON), run logs and figures |
| `reports/` | Word reports: findings report, knowledge base, cosmology without a model |
| `data_cosmo/` | the public observational data used; sources and URLs in `DATA_SOURCES.txt` |

`CHANGELOG.md` lists every version; `MANIFEST.txt` gives a SHA-256 checksum for every file.

## Re-running

Python 3 with PyTorch, NumPy, SciPy, Matplotlib and python-docx. From `code/`:

```
python run.py                       # main study -> results/
python cosmo_free.py 10 1800 late   # also late+cmb, ladder+cmb
python cosmo_report.py              # cosmology figures and report
python export_models.py             # trained networks -> C++ headers
```

The C++ programs build with MSYS2 UCRT64 GCC or with Microsoft Visual C++ (see `program/README.txt`).

## Data and credits

Observational data belong to their teams: Pantheon+ (Scolnic et al. 2022; Brout et al. 2022), DESI DR2 BAO (DESI Collaboration 2025), cosmic chronometers (Moresco et al.), Planck 2018, SH0ES (Riess et al. 2022). See `data_cosmo/DATA_SOURCES.txt`. Please cite them if you use these results.

Author: Andrew Thornett, Lichfield Radio Observatory ([astronomy.me.uk](https://astronomy.me.uk)). **Permanent beta**: amateur-produced, no guarantees, no liability for damage, no guaranteed security, use at your own risk. Please report problems to contact@astronomy.me.uk. Built with the help of Claude (Anthropic); results were checked by the author, who is responsible for the content.

## License

Code and programs: GNU AGPL-3.0 (see `LICENSE`), provided as is, without warranty. Third-party data keep their original terms.
