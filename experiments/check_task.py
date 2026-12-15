"""Oracle check for one or more tasks: reference passes all cases, starter compiles and fails.

Usage: uv run --no-project python experiments/check_task.py TASK [TASK ...] [--langs c,go]
Writes nothing. Prints one line per unit and exits non-zero on any failure.
"""

from __future__ import annotations

import argparse
import json
import shutil
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
import grading  # noqa: E402

TASKS = ROOT / "data" / "benchmark" / "tasks"


def _cc_copy(unit: Path, lang: str) -> grading.CmdResult:
    """compile_check on a scratch copy, so no build output lands in the benchmark."""
    with tempfile.TemporaryDirectory(prefix="bscl-cc-") as td:
        work = Path(td) / "unit"
        shutil.copytree(unit, work, ignore=shutil.ignore_patterns("target", ".git"))
        return grading.compile_check(work, lang)


def check_unit(task: str, lang: str) -> dict:
    tdir = TASKS / task
    meta = json.loads((tdir / "task.json").read_text())
    hidden = grading.load_cases(tdir / "hidden.json")
    public = grading.load_cases(tdir / "public.json")
    ref = grading.grade(tdir / lang / "reference", lang, hidden + public)
    starter = grading.grade(tdir / lang / "starter", lang, hidden + public)
    starter_cc = _cc_copy(tdir / lang / "starter", lang)
    ref_cc = _cc_copy(tdir / lang / "reference", lang)
    problems = []
    if not ref_cc.ok:
        problems.append("reference compile_check failed")
    if not ref.passed:
        bad = [f"{c.name}:{c.reason}" for c in ref.cases if not c.passed]
        problems.append(f"reference fails: {'build' if not ref.compiled else bad[:6]}")
    if not starter_cc.ok or not starter.compiled:
        problems.append("starter does not compile")
    if meta["tier"] == 3:
        targets = [c for c in starter.cases if c.target]
        others = [c for c in starter.cases if not c.target]
        if not targets:
            problems.append("no target cases")
        if any(c.passed for c in targets):
            problems.append("starter passes a target case: "
                            + ",".join(c.name for c in targets if c.passed))
        if any(not c.passed for c in others):
            problems.append("starter fails a non-target case: "
                            + ",".join(c.name for c in others if not c.passed)[:300])
    elif starter.passed:
        problems.append("starter passes all cases")
    out = {"task": task, "lang": lang, "ok": not problems, "problems": problems,
           "n_hidden": len(hidden), "n_public": len(public)}
    if not ref.compiled:
        out["ref_build_log"] = ref.build_log[-3000:]
    if not ref_cc.ok:
        out["ref_cc_log"] = ref_cc.output[-3000:]
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("tasks", nargs="+")
    ap.add_argument("--langs", default=",".join(grading.LANGS))
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    jobs = [(t, lang) for t in a.tasks for lang in a.langs.split(",")]
    with ThreadPoolExecutor(max_workers=4) as ex:
        results = list(ex.map(lambda j: check_unit(*j), jobs))
    for r in results:
        if a.json:
            print(json.dumps(r))
        else:
            print(f"{'OK  ' if r['ok'] else 'FAIL'} {r['task']}/{r['lang']} "
                  f"hidden={r['n_hidden']} {'; '.join(r['problems'])}")
            for k in ("ref_build_log", "ref_cc_log"):
                if k in r:
                    print(r[k])
    return 0 if all(r["ok"] for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
