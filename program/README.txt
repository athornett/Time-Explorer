TIME EXPLORER - Windows programs
================================

Two programs run the models produced by the Time Explorer project. Each is a single file: no
installation, no Python, no internet, no other files needed (64-bit Windows 10/11).

  TimeExplorer.exe      the main program, with a window and charts. Double-click it.
  TimeExplorerCLI.exe   the same calculations in a command prompt (for scripts and tables).

Windows may show a SmartScreen warning the first time because the programs are not code-signed:
choose "More info", then "Run anyway".

THE WINDOW (TimeExplorer.exe)
-----------------------------
Choose a page in the left-hand panel. Results update as you type; the "Examples" lists fill in
typical values. The "screenshots" folder shows every page.

  Cosmology without a model (follow-up experiment)
    Age of the Universe   the age from each data combination, with uncertainty ranges
    Redshift explorer     light-travel time and the three kinds of distance for any redshift
                          (e.g. the galaxy JADES-GS-z14-0 at z = 14.32, or the CMB at z = 1089.9)
    Expansion history     the learned expansion rate H(z) and deceleration q(z), with the spread of
                          the 10 networks; "Save table as CSV" exports it for a spreadsheet
  Laws of time discovered (main study)
    Clocks in orbit       how much faster a clock in orbit runs (GPS: +38.6 microseconds per day)
    Orbits (Kepler)       orbital period for any central mass and orbit size
    Black holes & Planck time   three time-scales of a mass and the invariants between them
    Arrow of time         how well you can tell whether a film of a molecular process runs forwards
  About & self-test       version; "Run self-test" checks the program against the Python models

FILMS (new in v005)
-------------------
The button "Make a film..." at the bottom left makes a narrated film (.mp4) with two synthesised
voices, a woman and a man, that take turns:
  Tour of the program   every page, in the program's own window
  Results               what the networks say about the age of the Universe, distances, clocks,
                        orbits and the arrow of time, calculated while the film is prepared
  Both                  the tour, then the results
Choose about 2, 5, 10 or 15 minutes, or everything. The film never repeats itself to fill the time:
there are about 4 minutes of tour and 6 to 7 minutes of results. "Read the words" shows the text
first. A file with subtitles (.srt) is written beside the film. The film is made on your computer,
with what Windows 10 and 11 already have; nothing is sent anywhere.
From a command prompt:
  TimeExplorer.exe --film both --minutes 5 --out my_film.mp4

THE CONSOLE VERSION (TimeExplorerCLI.exe)
-----------------------------------------
Run it from a Command Prompt or PowerShell window:

  TimeExplorerCLI.exe                  menu
  TimeExplorerCLI.exe age              age of the Universe without a cosmological model
  TimeExplorerCLI.exe age 1            ...using late-Universe data only (1), +CMB (2, default), +Cepheids (3)
  TimeExplorerCLI.exe z 14.32          distances, light-travel time and H(z) for a galaxy at redshift 14.32
  TimeExplorerCLI.exe csv table.csv    the learned expansion history as a spreadsheet table
  TimeExplorerCLI.exe selftest         checks the C++ model reproduces the original Python/PyTorch model
  TimeExplorerCLI.exe version          shows the release version (number and date)

WHAT IS INSIDE
--------------
1. Cosmology without a model. A neural network learned the expansion rate of the Universe, H(z),
   directly from real observations: 1,580 Pantheon+ Type Ia supernovae (full covariance), DESI DR2
   baryon acoustic oscillations, 15 cosmic-chronometer H(z) values and the Planck CMB acoustic
   angle. It was never given the standard (Lambda-CDM) model. The programs evaluate the best-fit
   network exactly, from its trained weights, and use the ensemble of networks fitted to resampled
   data for the uncertainty ranges.
   Three data combinations:
     1  late-Universe data only (supernovae, BAO, chronometers)
     2  + CMB acoustic angle (teaches the network about the early Universe)   [default]
     3  + Cepheid-calibrated supernovae (the SH0ES distance ladder)
   Beyond redshift 2.4 there are no supernova/BAO/chronometer data; there the network's learned
   early-Universe law is used: E^2 = A(1+z)^(2n) + radiation, with n learned from the CMB (fixed at
   1.5, matter-like, for data combination 1).

2. Laws of time the system discovered (main study):
     clock rate  (dtau/dt)^2 = 1 - v^2/c^2 - 2GM/(rc^2)
     Kepler's third law from 17 real orbits
     black-hole and quantum time-scales, and the invariants t_s*t_QSL = pi*t_P^2 etc.
     the arrow of time: ln(P_forward/P_backward) = 0.946 W/kT - 0.076

BUILDING FROM SOURCE (folder "source")
--------------------------------------
With GCC from MSYS2 UCRT64:
  windres TimeExplorer.rc -O coff -o TimeExplorer_res.o
  g++ -O2 -std=c++17 -static -mwindows -municode -o TimeExplorer.exe TimeExplorerGUI.cpp TimeExplorer_res.o -lgdiplus -lcomctl32 -lcomdlg32 -lole32 -lshell32 -luuid
  g++ -O2 -std=c++17 -static -o TimeExplorerCLI.exe TimeExplorer.cpp
Or with Microsoft Visual C++:
  powershell -ExecutionPolicy Bypass -File build_msvc.ps1
te_film.h holds the pictures and words of the film; lro_film.hpp and lro_film_voice.h are the LRO Film
Maker for C++ (Andrew Thornett, GNU AGPL-3.0).
te_core.h holds the models, shared by both programs. model_data.h holds the trained weights and was
generated by time_explorer/export_models.py; selftest_data.h holds the Python reference values used
by the self-test; version.h is written by time_explorer/release.py.
