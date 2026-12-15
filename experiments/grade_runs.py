"""Grade every unit of a run on the hidden tests, after submission.

Usage: uv run --no-project python experiments/grade_runs.py --run RUN_NAME [--workers 8]
Writes results/RUN_NAME/graded.jsonl (one row per unit) and per-unit hidden logs into the run.
"""

from __future__ import annotations

import argparse
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
import classify  # noqa: E402
import grading  # noqa: E402

TASKS = ROOT / "data" / "benchmark" / "tasks"
MATCHED_TURN_BUDGET = 25


def source_files(d: Path) -> dict[str, str]:
    out = {}
    for p in sorted(d.rglob("*")):
        rel = p.relative_to(d)
        if p.is_file() and not ({"target", ".git"} & set(rel.parts)):
            out[str(rel)] = p.read_text(errors="replace")
    return out


def changed(a: Path, b: Path) -> set[str]:
    fa, fb = source_files(a), source_files(b)
    return {k for k in fa.keys() | fb.keys() if fa.get(k) != fb.get(k)}


def tool_calls(adir: Path) -> list[tuple[int, str]]:
    t = adir / "transcript.jsonl"
    if not t.exists():
        return []
    # A failed write leaves the workspace unchanged and makes no snapshot, so it is not a draft.
    return [(r["turn"], r["tool"] + ("_failed" if r["error"] else ""))
            for r in map(json.loads, t.read_text().splitlines())]


def draft_dir(adir: Path, turn: int | None, starter: Path) -> Path:
    return starter if turn is None else adir / "drafts" / f"turn_{turn:03d}"


def grade_dir(d: Path, lang: str, hidden: list[dict]) -> grading.GradeResult:
    return grading.grade(d, lang, hidden)


def grade_unit(st: dict) -> dict:
    task, lang, rung = st["task"], st["lang"], st["rung"]
    tdir = TASKS / task
    tier = json.loads((tdir / "task.json").read_text())["tier"]
    hidden = grading.load_cases(tdir / "hidden.json")
    starter = tdir / lang / "starter"
    adir = ROOT / st["attempt_dir"]
    final = adir / "drafts" / "final"
    g = grade_dir(final, lang, hidden)
    (adir / "hidden_result.json").write_text(json.dumps(g.to_json(), indent=1))
    calls = tool_calls(adir)
    files = changed(starter, final)
    gold = changed(starter, tdir / lang / "reference")
    cat = classify.classify(tier=tier, compiled=g.compiled, passed=g.passed,
                            case_reasons=[c.reason for c in g.cases], changed_files=files,
                            gold_files=gold, ended_with_submit=bool(st.get("submitted")))
    row = {k: st[k] for k in ("model", "task", "lang", "rung", "wall_s", "usage", "dropped",
                              "submitted", "turn_cap_hit", "ended_by", "n_attempts")}
    row.update({"tier": tier, "pass": g.passed, "compiled": g.compiled, "category": cat.value,
                "hidden_passed": sum(c.passed for c in g.cases), "hidden_total": len(hidden),
                "turns": len(calls), "changed_files": sorted(files), "gold_files": sorted(gold),
                "touched_gold": bool(files & gold),
                "tool_counts": {t: sum(1 for _, x in calls if x == t) for _, t in calls}})
    if rung == 0:
        d1 = classify.first_complete_draft_turn(calls)
        g1 = grade_dir(draft_dir(adir, d1, starter), lang, hidden)
        row.update({"draft1_turn": d1, "draft1_pass": g1.passed, "draft1_compiled": g1.compiled})
    else:
        if len(calls) <= MATCHED_TURN_BUDGET:
            row.update({"at25_pass": g.passed, "at25_compiled": g.compiled})
        else:
            t25 = classify.last_write_at_or_before(calls, MATCHED_TURN_BUDGET)
            g25 = grade_dir(draft_dir(adir, t25, starter), lang, hidden)
            row.update({"at25_pass": g25.passed, "at25_compiled": g25.compiled})
    return row


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--run", required=True)
    ap.add_argument("--workers", type=int, default=8)
    a = ap.parse_args()
    status = [json.loads(x) for x in
              (ROOT / "runs" / a.run / "unit_status.jsonl").read_text().splitlines()]
    with ThreadPoolExecutor(max_workers=max(1, min(a.workers, 16))) as ex:
        rows = list(ex.map(grade_unit, status))
    out = ROOT / "results" / a.run
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "graded.jsonl", "w") as f:
        for r in rows:
            f.write(json.dumps(r) + "\n")
    n = len(rows)
    print(f"graded {n} units, pass {sum(r['pass'] for r in rows)}/{n}, "
          f"dropped {sum(r['dropped'] for r in rows)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
