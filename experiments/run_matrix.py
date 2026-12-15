"""Run a set of units in parallel with codex and write a run manifest.

Usage:
  BSCL_CODEX_HOME=<isolated codex home> uv run --no-project python experiments/run_matrix.py \
      --name RUN_NAME --models gpt-6-luna,gpt-6.1-sol [--tasks a,b] [--langs c,go] \
      [--rungs 0,1,2] [--workers 32]

Dropped calls (codex error exit, error events, truncation) are rerun once after the batch.
Rate-limit errors are retried with bounded exponential back-off. Every attempt is kept.
"""

from __future__ import annotations

import argparse
import json
import platform
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import qwen_agent  # noqa: E402
import run_unit  # noqa: E402

ROOT = run_unit.ROOT
MAX_RATE_RETRIES = 4
BACKOFF_S = (60, 120, 240, 480)


def all_tasks() -> list[str]:
    return sorted(p.name for p in run_unit.TASKS.iterdir() if (p / "task.json").is_file())


def is_dropped(rec: dict) -> bool:
    if rec.get("submitted") or rec.get("turn_cap_hit"):
        return bool(rec.get("truncated"))
    return rec["returncode"] not in (0, None) and rec["ended_by"] == "codex_exit" \
        or bool(rec.get("codex_errors")) or bool(rec.get("truncated")) \
        or rec["ended_by"] == "hang_limit"


def run_with_retries(unit: tuple, base: Path) -> dict:
    model, task, lang, rung = unit
    udir = base / "units" / model / task / lang / f"r{rung}"
    attempts = []
    for k in range(MAX_RATE_RETRIES + 2):
        n_prev = len(list(udir.glob("attempt_*"))) if udir.exists() else 0
        adir = udir / f"attempt_{n_prev + 1}"
        runner = qwen_agent.run_once if model.startswith("qwen") else run_unit.run_once
        rec = runner(model, task, lang, rung, adir)
        rec["attempt_dir"] = str(adir.relative_to(ROOT))
        attempts.append(rec)
        if rec["rate_limited"] and is_dropped(rec) and k < MAX_RATE_RETRIES:
            time.sleep(BACKOFF_S[k])
            continue
        break
    final = dict(attempts[-1])
    final["n_attempts"] = len(attempts)
    final["n_rate_limited"] = sum(a["rate_limited"] and is_dropped(a) for a in attempts)
    final["dropped"] = is_dropped(final)
    return final


def finished_units(base: Path, units: list[tuple]) -> list[dict]:
    """Latest attempt of each unit that wrote status.json and was not dropped."""
    out = []
    for model, task, lang, rung in units:
        udir = base / "units" / model / task / lang / f"r{rung}"
        tries = sorted(udir.glob("attempt_*"), key=lambda d: int(d.name.split("_")[1]))
        if not tries or not (tries[-1] / "status.json").exists():
            continue
        rec = json.loads((tries[-1] / "status.json").read_text())
        rec["attempt_dir"] = str(tries[-1].relative_to(ROOT))
        rec["n_attempts"] = len(tries)
        rec["n_rate_limited"] = 0
        rec["dropped"] = is_dropped(rec)
        if not rec["dropped"]:
            out.append(rec)
    return out


def env_record() -> dict:
    def out(cmd):
        try:
            return subprocess.run(cmd, capture_output=True, text=True, timeout=60).stdout.strip()
        except (OSError, subprocess.TimeoutExpired) as e:
            return f"unavailable: {e}"
    return {"clang": out(["clang", "--version"]).splitlines()[0],
            "rustc": out(["rustc", "--version"]), "cargo": out(["cargo", "--version"]),
            "go": out(["go", "version"]), "codex": out(["codex", "--version"]),
            "platform": platform.platform(), "python": platform.python_version(),
            "codex_reasoning_effort": "medium (isolated CODEX_HOME config.toml)"}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--name", required=True)
    ap.add_argument("--models", required=True)
    ap.add_argument("--tasks", default="")
    ap.add_argument("--langs", default="c,cpp,rust,go")
    ap.add_argument("--rungs", default="0,1,2")
    ap.add_argument("--workers", type=int, default=32)
    ap.add_argument("--resume", action="store_true",
                    help="keep finished, not dropped units of this run and run only the rest")
    a = ap.parse_args()
    if not 1 <= a.workers <= 32:
        ap.error("--workers must be 1..32")
    tasks = a.tasks.split(",") if a.tasks else all_tasks()
    units = [(m, t, lang, int(r)) for m in a.models.split(",") for t in tasks
             for lang in a.langs.split(",") for r in a.rungs.split(",")]
    base = ROOT / "runs" / a.name
    base.mkdir(parents=True, exist_ok=True)
    results: list[dict] = finished_units(base, units) if a.resume else []
    done = {(r["model"], r["task"], r["lang"], r["rung"]) for r in results}
    todo = [u for u in units if u not in done]
    manifest = {"name": a.name, "argv": sys.argv, "started": time.time(), "units": len(units),
                "resumed_kept": len(results), "units_run": len(todo),
                "turn_cap": run_unit.TURN_CAP, "env": env_record()}
    # A resume writes its own manifest so the first one stays as evidence.
    mname = f"manifest_resume_{int(time.time())}.json" if a.resume else "manifest.json"
    (base / mname).write_text(json.dumps(manifest, indent=1))
    units = todo
    with ThreadPoolExecutor(max_workers=a.workers) as ex:
        futs = {ex.submit(run_with_retries, u, base): u for u in units}
        for i, f in enumerate(as_completed(futs), 1):
            rec = f.result()
            results.append(rec)
            print(f"[{i}/{len(units)}] {rec['model']} {rec['task']} {rec['lang']} "
                  f"r{rec['rung']} {rec['ended_by']} {rec['wall_s']}s "
                  f"dropped={rec['dropped']}", flush=True)
    dropped = [r for r in results if r["dropped"]]
    rerun: list[dict] = []
    if dropped:
        print(f"rerunning {len(dropped)} dropped units", flush=True)
        with ThreadPoolExecutor(max_workers=a.workers) as ex:
            rerun = list(ex.map(lambda r: run_with_retries(
                (r["model"], r["task"], r["lang"], r["rung"]), base), dropped))
        keep = {(r["model"], r["task"], r["lang"], r["rung"]): r for r in rerun}
        results = [keep.get((r["model"], r["task"], r["lang"], r["rung"]), r) for r in results]
    manifest.update({"finished": time.time(), "n_dropped_first_pass": len(dropped),
                     "n_still_dropped": sum(r["dropped"] for r in results)})
    (base / mname).write_text(json.dumps(manifest, indent=1))
    with open(base / "unit_status.jsonl", "w") as f:
        for r in sorted(results, key=lambda r: (r["model"], r["task"], r["lang"], r["rung"])):
            f.write(json.dumps(r) + "\n")
    print(json.dumps({k: manifest[k] for k in ("n_dropped_first_pass", "n_still_dropped")}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
