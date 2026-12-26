"""Make a numbered, dated release ZIP of everything.

    python release.py "what changed" ["another change" ...]

1. Raises the version number by one and records today's date (version.py, ../VERSION.json).
2. Regenerates the Word reports so their header shows the version.
3. Rebuilds both programs with the version built in: TimeExplorer.exe (window/GUI) and
   TimeExplorerCLI.exe (console). Runs the self-test, and opens the GUI briefly to save a
   screenshot of every page (also a smoke test of the GUI).
4. Stages the package, writes START_HERE.txt, CHANGELOG.md and MANIFEST.txt (SHA-256 of every file),
   stamps the version into every .docx's document properties, and writes
   ../releases/Time_Explorer_vNNN_YYYY-MM-DD.zip.
5. Also writes ../releases/Time_Explorer_vNNN_YYYY-MM-DD_public.zip for GitHub: the same minus private
   material (a draft reply, and the whole paper/ folder: no draft papers on GitHub), with
   absolute folder paths and e-mail addresses scrubbed from every text file.
If any step fails, the version number is rolled back and no ZIP is written.
"""
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

import version as VER

HERE = VER.HERE
ROOT = VER.ROOT
CPP = os.path.join(ROOT, "cpp")
REL = os.path.join(ROOT, "releases")
GPP_DIRS = [r"C:\msys64\ucrt64\bin"]

PRE_VERSIONING = """## Before versioning (unnumbered deliveries)

- 2026-12-11: Time Explorer built: self-learning neural networks on validated facts about time; laws found.
- 2026-12-11: Figures and Word reports (findings report, knowledge base); first results ZIP.
- 2026-12-12: Notation tables and inline definitions added (reviewer: "terms like τ undefined").
- 2026-12-13: Paper for the Journal of SARA with references; results ZIP.
- 2026-12-14: Cosmology without a model (suggested by a correspondent); Windows program TimeExplorer.exe (C++); results ZIP.
"""


def run(cmd, cwd, env=None):
    print("  $", " ".join(cmd))
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, encoding="utf8", errors="replace")
    if r.returncode:
        raise RuntimeError(f"{' '.join(cmd)} failed:\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}")
    return r.stdout


SHOTS = ["1_age", "1b_age_late", "2_redshift", "2b_redshift_cmb", "3_expansion", "3b_deceleration", "4_clock",
         "5_kepler", "6_blackhole", "7_arrow", "8_about"]


def build_exe(v):
    with open(os.path.join(CPP, "version.h"), "w") as f:
        f.write(f'#pragma once\n#define TE_VERSION "{VER.label(v)}"\n#define TE_VERSION_NUM {v["number"]}\n')
    env = dict(os.environ)
    env["PATH"] = os.pathsep.join(GPP_DIRS + [env.get("PATH", "")])
    gpp = shutil.which("g++", path=env["PATH"])
    if gpp:
        windres = shutil.which("windres", path=env["PATH"])
        run([windres, "TimeExplorer.rc", "-O", "coff", "-o", "TimeExplorer_res.o"], CPP, env)
        run([gpp, "-O2", "-std=c++17", "-Wall", "-static", "-mwindows", "-municode", "-o", "TimeExplorer.exe",
             "TimeExplorerGUI.cpp", "TimeExplorer_res.o", "-lgdiplus", "-lcomctl32", "-lcomdlg32", "-lole32", "-lshell32", "-luuid"], CPP, env)
        run([gpp, "-O2", "-std=c++17", "-Wall", "-static", "-o", "TimeExplorerCLI.exe", "TimeExplorer.cpp"], CPP, env)
    else:       # without GCC: Microsoft Visual C++
        run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "build_msvc.ps1"], CPP)
    exe = os.path.join(CPP, "TimeExplorerCLI.exe")
    out = run([exe, "selftest"], CPP)
    if "all values match" not in out:
        raise RuntimeError("selftest failed:\n" + out)
    out = run([exe, "version"], CPP)
    if VER.label(v) not in out:
        raise RuntimeError("exe does not report the new version: " + out)
    shots = os.path.join(CPP, "screenshots")
    shutil.rmtree(shots, ignore_errors=True)
    os.makedirs(shots)
    print("  (the Time Explorer window opens for a few seconds to take screenshots)")
    subprocess.run([os.path.join(CPP, "TimeExplorer.exe"), "--shot", shots], timeout=120, check=True)
    missing = [s for s in SHOTS if not os.path.isfile(os.path.join(shots, s + ".png"))]
    if missing:
        raise RuntimeError("GUI smoke test failed; no screenshot for: " + ", ".join(missing))


def headline():
    s = json.load(open(os.path.join(HERE, "results", "cosmo_summary.json")))
    S, D = s["summary"], s["distances"]

    def r(x, k, d=2):
        return f"{x[k]['med']:.{d}f} ({x[k]['lo']:.{d}f}-{x[k]['hi']:.{d}f})"
    L, C, Lad = S["late"], S["late+cmb"], S["ladder+cmb"]
    return (f"  late-Universe data only : H0 {r(L, 'H0', 1)}; data fix only the last {L['t_data']['med']:.1f} Gyr; "
            f"age {L['age_matter']['med']:.2f} if early Universe matter-like\n"
            f"  + CMB acoustic angle    : H0 {r(C, 'H0', 1)}; age {r(C, 'age_nfit')} Gyr; "
            f"network learned n = {C['n']['med']:.3f} (matter = 1.5)\n"
            f"  + Cepheid ladder        : H0 {r(Lad, 'H0', 1)}; age {r(Lad, 'age_nfit')} Gyr - the Hubble tension\n"
            f"  Planck LCDM: 13.787 +/- 0.020 Gyr.  JADES-GS-z14-0 (z = 14.32): light travel {D['lt']:.1f} Gyr, "
            f"now {D['dc']:.1f} Gly away.")


def changelog(d):
    out = ["# Time Explorer - change log", "",
           "Releases are numbered v001, v002, ... in order; each carries its release date.", ""]
    for v in reversed(d["history"]):
        out.append(f"## {VER.label(v)}")
        out += [f"- {n}" for n in v["notes"]] + [""]
    return "\n".join(out) + "\n" + PRE_VERSIONING


PRIVATE = ["paper/SUBMISSION_NOTES.md", "paper/Thornett_Time_Explorer_JSARA.doc",
           "paper/Thornett_Time_Explorer_JSARA.docx"]
TEXT_EXT = (".py", ".md", ".txt", ".log", ".json", ".ps1", ".h", ".cpp", ".rc", ".manifest")
EMAIL_RE = re.compile(r"(?<![A-Za-z0-9._%+-])(?!contact@astronomy\.me\.uk)[A-Za-z0-9._%+-]+@(?!radio-astronomy\.org)[A-Za-z0-9-]+\.[A-Za-z0-9.-]+")
PATH_RE = re.compile(r"[A-Za-z]:\\[^\s\"']*?(?=time_explorer|cpp|data_cosmo|results|reports|paper|releases)", re.I)


def scrub(text):
    """Remove absolute folder paths (keeping the part inside the project) and e-mail addresses."""
    return EMAIL_RE.sub("<e-mail removed>", PATH_RE.sub("", text))


def make_public(tmp):
    """Copy the staged tree, drop private files and scrub text files; returns the new temp folder."""
    pub = tempfile.mkdtemp(prefix="te_public_")
    T = os.path.join(pub, "Time_Explorer")
    shutil.copytree(os.path.join(tmp, "Time_Explorer"), T)
    for rel in PRIVATE + ["reports/" + os.path.basename(f) for f in glob.glob(os.path.join(T, "reports", "DRAFT_*"))]:
        os.remove(os.path.join(T, rel))
    # the user wants no draft papers on GitHub: no paper/ folder, and not the scripts that hold the paper's text
    shutil.rmtree(os.path.join(T, "paper"))
    for fn in ("paper.py", "paper_figures.py", "finish_paper.ps1"):
        os.remove(os.path.join(T, "code", fn))
    os.remove(os.path.join(T, "MANIFEST.txt"))
    for r_, _, fs in os.walk(T):
        for fn in fs:
            if fn.endswith(TEXT_EXT):
                p = os.path.join(r_, fn)
                t = t0 = open(p, encoding="utf8", errors="strict").read()
                if fn == "START_HERE.txt":
                    t = re.sub(r"\n *DRAFT_reply[^\n]*", "", t)
                    t = re.sub(r"\npaper/ +Journal of SARA paper[^\n]*", "", t)
                n = scrub(t)
                if n != t0:
                    open(p, "w", encoding="utf8", newline="").write(n)
    write_manifest(T, "public ")
    return pub


def write_manifest(T, kind=""):
    lines = []
    for r_, _, fs in os.walk(T):
        for fn in sorted(fs):
            p = os.path.join(r_, fn)
            lines.append(f"{hashlib.sha256(open(p, 'rb').read()).hexdigest()}  {os.path.relpath(p, T).replace(os.sep, '/')}")
    with open(os.path.join(T, "MANIFEST.txt"), "w", encoding="utf8", newline="\n") as f:
        f.write(f"Time Explorer {kind}{VER.label(VER.current())} - SHA-256 checksums\n\n"
                + "\n".join(sorted(lines, key=lambda s: s[66:])) + "\n")


def zip_tree(tmp, out):
    if os.path.exists(out):
        raise RuntimeError(out + " already exists")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for r_, _, fs in os.walk(tmp):
            for fn in fs:
                p = os.path.join(r_, fn)
                z.write(p, os.path.relpath(p, tmp))
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        n = len(z.namelist())
    print(f"Wrote {out} ({n} files, {os.path.getsize(out) / 1e6:.1f} MB)")


def stage(v, d):
    tmp = tempfile.mkdtemp(prefix="te_release_")
    T = os.path.join(tmp, "Time_Explorer")
    parts = {
        "program": [os.path.join(CPP, f) for f in ["TimeExplorer.exe", "TimeExplorerCLI.exe", "README.txt"]],
        "program/source": [os.path.join(CPP, f) for f in
                           ["TimeExplorerGUI.cpp", "TimeExplorer.cpp", "te_core.h", "model_data.h", "selftest_data.h",
                            "version.h", "te_film.h", "lro_film.hpp", "lro_film_voice.h", "build_msvc.ps1", "TimeExplorer.rc", "TimeExplorer.manifest", "TimeExplorer.ico",
                            "export_check.json"]],
        "program/screenshots": [os.path.join(CPP, "screenshots", s + ".png") for s in SHOTS],
        "code": glob.glob(os.path.join(HERE, "*.py")) + [os.path.join(HERE, f) for f in ["finish_paper.ps1", "README.md"]],
        "paper": [os.path.join(ROOT, "paper", f) for f in ["SUBMISSION_NOTES.md", "Thornett_Time_Explorer_JSARA.doc",
                                                           "Thornett_Time_Explorer_JSARA.docx"]],
        "reports": [os.path.join(ROOT, "reports", f) for f in
                    ["Time_Explorer_Cosmology_Without_A_Model.docx",
                     "Time_Explorer_Findings_Report.docx", "Time_Explorer_Knowledge_Base.docx"]]
                   + glob.glob(os.path.join(ROOT, "reports", "DRAFT_reply_*.md")),
        "results": [f for e in ("json", "txt", "log") for f in glob.glob(os.path.join(HERE, "results", "*." + e))],
        "results/figures": glob.glob(os.path.join(HERE, "results", "figures", "*.png")),
        "paper/figures": glob.glob(os.path.join(ROOT, "paper", "figures", "*")),
        "data_cosmo": [f for e in ("dat", "txt", "cov") for f in glob.glob(os.path.join(ROOT, "data_cosmo", "*." + e))],
    }
    for sub, files in parts.items():
        os.makedirs(os.path.join(T, sub), exist_ok=True)
        for f in files:
            if not os.path.isfile(f):
                raise RuntimeError("missing file: " + f)
            shutil.copy2(f, os.path.join(T, sub))
    # version in every Word document's properties (File > Info), without changing its content
    from docx import Document
    for f in glob.glob(os.path.join(T, "**", "*.docx"), recursive=True):
        doc = Document(f)
        cp = doc.core_properties
        cp.version, cp.revision, cp.comments = VER.label(v), v["number"], f"Time Explorer release {VER.label(v)}"
        doc.save(f)
    shutil.copy2(os.path.join(ROOT, "DISCLAIMER.txt"), T)
    with open(os.path.join(T, "CHANGELOG.md"), "w", encoding="utf8") as f:
        f.write(changelog(d))
    with open(os.path.join(T, "START_HERE.txt"), "w", encoding="utf8") as f:
        f.write(f"""TIME EXPLORER - release {VER.label(v)}

EXPERIMENTAL: the results come from self-teaching neural networks. They are approximations that can be
wrong, not an authoritative account of what is known about time. Please read DISCLAIMER.txt.

Versions are numbered in order (v001, v002, ...) with their release date; see CHANGELOG.md.
The same version is shown in the report headers, in TimeExplorer.exe (title bar; file Properties > Details),
in "TimeExplorerCLI.exe version"
and in each Word file's properties. MANIFEST.txt lists a SHA-256 checksum for every file.

program/    TimeExplorer.exe - Windows program (with a window and charts) running the trained models (C++).
            Double-click to start. If SmartScreen warns (unsigned program): "More info" -> "Run anyway".
            TimeExplorerCLI.exe - the same calculations from a command prompt. See program/README.txt;
            program/screenshots shows every page.
reports/    Time_Explorer_Cosmology_Without_A_Model.docx - age of the Universe without LCDM (follow-up experiment)
            DRAFT_reply - draft reply (not sent)
            Time_Explorer_Findings_Report.docx, Time_Explorer_Knowledge_Base.docx - main study
paper/      Journal of SARA paper (.docx / .doc), figures, submission notes
results/    all numerical results (JSON), logs and figures
code/       Python source; README.md explains how to re-run everything; release.py makes the next version
data_cosmo/ public observational data used (sources in DATA_SOURCES.txt)

Cosmology headline (median of 10 networks, 16-84% range):
{headline()}
""")
    write_manifest(T)
    return tmp


def main(notes):
    if not notes:
        raise SystemExit('usage: python release.py "what changed" ["another change" ...]')
    backup = open(VER.VFILE, encoding="utf8").read() if os.path.exists(VER.VFILE) else None
    v = VER.bump(notes)
    print("Releasing", VER.label(v))
    tmp = pub = None
    try:
        for script in ("report.py", "cosmo_report.py"):
            run([sys.executable, script], HERE)
        build_exe(v)
        tmp = stage(v, VER.load())
        os.makedirs(REL, exist_ok=True)
        pub = make_public(tmp)
        zip_tree(tmp, os.path.join(REL, f"Time_Explorer_{VER.tag(v)}.zip"))
        zip_tree(pub, os.path.join(REL, f"Time_Explorer_{VER.tag(v)}_public.zip"))
        shutil.copy2(os.path.join(tmp, "Time_Explorer", "CHANGELOG.md"), os.path.join(ROOT, "CHANGELOG.md"))
    except BaseException:
        if backup is None:
            os.remove(VER.VFILE)
        else:
            open(VER.VFILE, "w", encoding="utf8").write(backup)
        print("Release failed; version number rolled back.")
        raise
    finally:
        for t in (tmp, pub):
            if t:
                shutil.rmtree(t, ignore_errors=True)


if __name__ == "__main__":
    main(sys.argv[1:])
