# Time Explorer - change log

Releases are numbered v001, v002, ... in order; each carries its release date.

## v007 (2026-12-26)
- Corrected: the opening card of a film named version v005. It now takes the version from the program

## v006 (2026-12-26)
- Wording only: the report, one chart title and the notes are more general. The results, the models and the program are unchanged

## v005 (2026-12-25)
- New: the button "Make a film..." makes a narrated film (.mp4) with two synthesised voices, a woman and a man: a tour of the program, its results, or both, in a choice of lengths; also from the command line (TimeExplorer.exe --film)
- The results film also shows how light from a very distant galaxy first lost ground before it reached us, calculated from the learned expansion
- Can also be built with Microsoft Visual C++ (build_msvc.ps1); all self-test values are unchanged

## v004 (2026-12-16)
- Clear notice that Time Explorer is an experimental neural-network (machine-learning) tool whose results are approximations, not an authoritative account of what is known about time: new DISCLAIMER.txt, top of START_HERE.txt and the GitHub page, the program's About page and the console banner
- Public package for GitHub leaves out all paper material (paper folder and paper-building scripts)

## v003 (2026-12-16)
- Project moved to D:\Claude Code Projects\Time Explorer
- New: a public package (Time_Explorer_vNNN_DATE_public.zip) for GitHub, without a private draft letter or the paper (which carries the author's e-mail address); folder paths and e-mail addresses scrubbed from text files
- Published on GitHub: https://github.com/athornett/Time-Explorer

## v002 (2026-12-14)
- New: TimeExplorer.exe now has a window (GUI) with 8 pages, live results as you type, example values and charts: age of the Universe, redshift explorer, expansion history (with CSV export), clocks in orbit, Kepler orbits, black holes and Planck time, arrow of time, self-test
- The console program is now TimeExplorerCLI.exe (same commands and output as before)
- Both programs share one model file (te_core.h); program icon; version shown in the title bar and in the file's Properties; screenshots of every page in program/screenshots

## v001 (2026-12-14)
- First numbered release: everything to date (main study, reports, JSARA paper, cosmology without a model, TimeExplorer.exe)
- Versioning introduced: version shown in report headers, in TimeExplorer.exe ("version" command and menu banner) and in Word document properties; CHANGELOG.md and SHA-256 MANIFEST.txt added
- TimeExplorer.exe: input checks for negative or zero values

## Before versioning (unnumbered deliveries)

- 2026-12-11: Time Explorer built: self-learning neural networks on validated facts about time; laws found.
- 2026-12-11: Figures and Word reports (findings report, knowledge base); first results ZIP.
- 2026-12-12: Notation tables and inline definitions added (reviewer: "terms like τ undefined").
- 2026-12-13: Paper for the Journal of SARA with references; results ZIP.
- 2026-12-14: Cosmology without a model (suggested by a correspondent); Windows program TimeExplorer.exe (C++); results ZIP.
