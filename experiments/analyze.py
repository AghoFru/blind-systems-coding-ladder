"""Derive all measures from graded runs: CSV tables with Wilson and paired task-bootstrap CIs.

Usage: uv run --no-project python experiments/analyze.py --runs RUN[,RUN] --out results/NAME
Bootstrap: 10,000 resamples of the 12 tasks (clusters), seed 20261214. All rows of a task
(every model, language, and rung) stay together, so rung differences are paired.
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import random
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
import stats  # noqa: E402
from classify import Failure  # noqa: E402

SEED = 20261214
LANGS = ("c", "cpp", "rust", "go")
ALL = "all"


def load(runs: list[str]) -> list[dict]:
    """Rows of all runs. A later run replaces a unit (model, task, lang, rung) of an earlier one.

    Used for the semver-range rerun after the spec correction (paper, Section 3).
    """
    rows: dict[tuple, dict] = {}
    for r in runs:
        for x in (ROOT / "results" / r / "graded.jsonl").read_text().splitlines():
            row = json.loads(x)
            row["source_run"] = r
            rows[(row["model"], row["task"], row["lang"], row["rung"])] = row
    return list(rows.values())


def clusters(rows: list[dict]) -> dict[str, list[dict]]:
    c = defaultdict(list)
    for r in rows:
        c[r["task"]].append(r)
    return dict(c)


def sel(rows, **kw):
    # model=ALL is the cross-model pool. It holds only models that ran every unit, because a
    # pool over different task sets mixes a task effect into the model average.
    return [r for r in rows if all((r["in_pool"] if k == "model" else True) if v == ALL
                                   else r[k] == v for k, v in kw.items())]


def mark_pool(rows: list[dict], requested: list[str]) -> list[str]:
    units = defaultdict(set)
    for r in rows:
        units[r["model"]].add((r["task"], r["lang"], r["rung"]))
    full = max(len(u) for u in units.values())
    pool = sorted(m for m, u in units.items() if len(u) == full)
    if requested:
        missing = [m for m in requested if m not in pool]
        if missing:
            raise SystemExit(f"--pool-models without full coverage: {missing}")
        pool = sorted(requested)
    for r in rows:
        r["in_pool"] = r["model"] in pool
    return pool


def boot(rows, fn, seed_offset):
    return stats.cluster_bootstrap(clusters(rows), fn, random.Random(SEED + seed_offset))


def write_csv(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        for r in rows:
            w.writerow({k: (round(v, 4) if isinstance(v, float) else v) for k, v in r.items()})


def pass_rates(rows, models):
    out, i = [], 0
    for m in models + [ALL]:
        for lang in LANGS + (ALL,):
            for tier in (1, 2, 3, ALL):
                for rung in (0, 1, 2):
                    sub = sel(rows, model=m, lang=lang, tier=tier, rung=rung)
                    if not sub:
                        continue
                    k, n = sum(r["pass"] for r in sub), len(sub)
                    lo, hi = stats.wilson(k, n)
                    b = boot(sub, stats.rate, i)
                    i += 1
                    out.append({"model": m, "lang": lang, "tier": tier, "rung": rung, "k": k,
                                "n": n, "rate": k / n, "wilson_lo": lo, "wilson_hi": hi,
                                "boot_lo": b["lo"], "boot_hi": b["hi"]})
    return out


def _diff(a_rung, b_rung, key="pass"):
    def f(rows):
        a = [r for r in rows if r["rung"] == a_rung]
        b = [r for r in rows if r["rung"] == b_rung]
        return stats.rate(a, key) - stats.rate(b, key) if a and b else math.nan
    return f


def _ratio(rows):
    r0 = [r for r in rows if r["rung"] == 0]
    r2 = [r for r in rows if r["rung"] == 2]
    if not r0 or not r2 or not any(r["pass"] for r in r2):
        return math.nan
    return stats.rate(r0) / stats.rate(r2)


def fir_and_gains(rows, models):
    fir, gains, i = [], [], 1000
    for m in models + [ALL]:
        for lang in LANGS + (ALL,):
            for tier in (1, 2, 3, ALL):
                sub = sel(rows, model=m, lang=lang, tier=tier)
                if not sub:
                    continue
                b = boot(sub, _ratio, i)
                fir.append({"model": m, "lang": lang, "tier": tier, "fir": b["point"],
                            "boot_lo": b["lo"], "boot_hi": b["hi"],
                            "n_undefined": b["n_undefined"]})
                i += 1
            sub = sel(rows, model=m, lang=lang)
            if not sub:
                continue
            for name, (a, bb) in {"compiler_gain_R1_minus_R0": (1, 0),
                                  "runtime_gain_R2_minus_R1": (2, 1),
                                  "total_gain_R2_minus_R0": (2, 0)}.items():
                b = boot(sub, _diff(a, bb), i)
                i += 1
                gains.append({"model": m, "lang": lang, "measure": name, "point": b["point"],
                              "boot_lo": b["lo"], "boot_hi": b["hi"]})
    return fir, gains


def pass_given_compiles(rows, models):
    out, i = [], 3000
    for m in models + [ALL]:
        for lang in LANGS + (ALL,):
            for rung in (0, 1, 2, ALL):
                sub = sel(rows, model=m, lang=lang, rung=rung)
                comp = [r for r in sub if r["compiled"]]
                if not sub:
                    continue
                k, n = sum(r["pass"] for r in comp), len(comp)
                lo, hi = stats.wilson(k, n)

                def f(rs):
                    c = [r for r in rs if r["compiled"]]
                    return stats.rate(c) if c else math.nan
                b = boot(sub, f, i)
                i += 1
                out.append({"model": m, "lang": lang, "rung": rung, "n_units": len(sub),
                            "compile_rate": n / len(sub), "n_compiled": n, "k_pass": k,
                            "p_pass_given_compiles": k / n if n else math.nan,
                            "wilson_lo": lo, "wilson_hi": hi, "boot_lo": b["lo"],
                            "boot_hi": b["hi"]})
    return out


def taxonomy(rows):
    # Per model only: models ran on different task sets, so a cross-model pool is not defined.
    out = []
    for m in sorted({r["model"] for r in rows}):
        for lang in LANGS + (ALL,):
            for rung in (0, 1, 2):
                for tier in (1, 2, 3, ALL):
                    sub = sel(rows, model=m, lang=lang, rung=rung, tier=tier)
                    if not sub:
                        continue
                    c = Counter(r["category"] for r in sub)
                    out.append({"model": m, "lang": lang, "rung": rung, "tier": tier,
                                "n": len(sub), **{f.value: c.get(f.value, 0) for f in Failure}})
    return out


def draft_transitions(rows):
    out = []
    for m in sorted({r["model"] for r in rows}) + [ALL]:
        for lang in LANGS + (ALL,):
            sub = sel(rows, model=m, lang=lang, rung=0)
            if not sub:
                continue
            c = Counter((r["draft1_pass"], r["pass"]) for r in sub)
            out.append({"model": m, "lang": lang, "n": len(sub),
                        "fail_to_fail": c[(False, False)], "fail_to_pass": c[(False, True)],
                        "pass_to_fail": c[(True, False)], "pass_to_pass": c[(True, True)],
                        "draft1_compiled": sum(r["draft1_compiled"] for r in sub),
                        "final_compiled": sum(r["compiled"] for r in sub)})
    return out


def matched_budget(rows):
    out = []
    for m in sorted({r["model"] for r in rows}):
        for lang in LANGS + (ALL,):
            for rung in (1, 2):
                sub = sel(rows, model=m, lang=lang, rung=rung)
                if not sub:
                    continue
                k = sum(r["at25_pass"] for r in sub)
                lo, hi = stats.wilson(k, len(sub))
                out.append({"model": m, "lang": lang, "rung": rung, "n": len(sub),
                            "k_at25": k, "rate_at25": k / len(sub),
                            "rate_final": stats.rate(sub), "wilson_lo": lo, "wilson_hi": hi,
                            "units_over_25_turns": sum(r["turns"] > 25 for r in sub)})
    return out


def usage(rows):
    out = []
    for m in sorted({r["model"] for r in rows}):
        for rung in (0, 1, 2):
            sub = sel(rows, model=m, rung=rung)
            if sub:
                out.append({"model": m, "rung": rung, "n": len(sub),
                            "mean_turns": sum(r["turns"] for r in sub) / len(sub),
                            "mean_wall_s": sum(r["wall_s"] for r in sub) / len(sub),
                            "input_tokens": sum(r["usage"]["input_tokens"] for r in sub),
                            "output_tokens": sum(r["usage"]["output_tokens"] for r in sub),
                            "turn_cap_hits": sum(bool(r["turn_cap_hit"]) for r in sub),
                            "no_submit": sum(not r["submitted"] for r in sub),
                            "dropped": sum(bool(r["dropped"]) for r in sub)})
    return out


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--pool-models", default="",
                    help="models in the cross-model pool (default: all with full coverage)")
    a = ap.parse_args()
    rows = load(a.runs.split(","))
    pool = mark_pool(rows, [m for m in a.pool_models.split(",") if m])
    models = sorted({r["model"] for r in rows})
    out = ROOT / a.out
    write_csv(out / "pass_rates.csv", pass_rates(rows, models))
    fir, gains = fir_and_gains(rows, models)
    write_csv(out / "fir.csv", fir)
    write_csv(out / "gains.csv", gains)
    write_csv(out / "pass_given_compiles.csv", pass_given_compiles(rows, models))
    write_csv(out / "taxonomy.csv", taxonomy(rows))
    write_csv(out / "draft_transitions.csv", draft_transitions(rows))
    write_csv(out / "matched_budget.csv", matched_budget(rows))
    write_csv(out / "usage.csv", usage(rows))
    (out / "sources.json").write_text(json.dumps(
        {"runs": a.runs.split(","), "n_rows": len(rows), "pool_models": pool, "bootstrap_resamples": stats.N_BOOT,
         "seed": SEED}, indent=1))
    print(f"wrote {out} from {len(rows)} rows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
