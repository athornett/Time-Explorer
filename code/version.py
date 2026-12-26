"""Release versioning: sequential numbers (v001, v002, ...) with the release date.

The current version lives in ../VERSION.json. Every release increases the number by one and records
today's date, so numbers and dates increase together. Reports, the Windows program and the ZIP name
all carry the same label.
"""
import json
import os
from datetime import date

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
VFILE = os.path.join(ROOT, "VERSION.json")


def load():
    if not os.path.exists(VFILE):
        return {"current": None, "history": []}
    with open(VFILE, encoding="utf8") as f:
        return json.load(f)


def current():
    return load()["current"]


def label(v=None):
    """'v001 (2026-12-14)', or '' before the first release."""
    v = v or current()
    return f"v{v['number']:03d} ({v['date']})" if v else ""


def tag(v=None):
    """'v001_2026-12-14': used in file names, so names sort by version and by date."""
    v = v or current()
    return f"v{v['number']:03d}_{v['date']}"


def bump(notes):
    d = load()
    prev = d["current"]
    today = date.today().isoformat()
    if prev and today < prev["date"]:
        raise SystemExit(f"Clock is earlier than the last release date {prev['date']}; refusing to release.")
    new = {"number": (prev["number"] + 1) if prev else 1, "date": today, "notes": list(notes)}
    d["current"] = new
    d["history"].append(new)
    with open(VFILE, "w", encoding="utf8") as f:
        json.dump(d, f, indent=1, ensure_ascii=False)
    return new
