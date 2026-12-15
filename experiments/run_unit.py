"""Run one (model, task, language, rung) unit with codex exec and the harness MCP server.

The model works in a fresh temporary workspace that holds only the starter. Hidden tests stay
in data/benchmark and are never copied; grading happens later in experiments/grade_runs.py.
"""

from __future__ import annotations

import json
import os
import shutil
import signal
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TASKS = ROOT / "data" / "benchmark" / "tasks"
HARNESS = ROOT / "src" / "harness.py"
CODEX_HOME = Path(os.environ.get("BSCL_CODEX_HOME", ""))
UV = shutil.which("uv") or "uv"
TURN_CAP = {0: 25, 1: 40, 2: 40}
HANG_LIMIT_S = 3600  # ends only a hung call, never a slow answer
POST_SUBMIT_WAIT_S = 120
RATE_LIMIT_MARKERS = ("rate limit", "rate_limit", "429", "too many requests")
DISABLED_FEATURES = ("shell_tool", "unified_exec", "view_image", "browser_use", "computer_use",
                     "apps", "sleep_tool", "multi_agent", "image_generation", "plugins", "goals",
                     "hooks", "remote_plugin")

LANG_NAME = {"c": "C11", "cpp": "C++20", "rust": "Rust", "go": "Go"}
BUILD_TEXT = {
    "c": "clang -std=c11 -Wall -Wextra -Werror src/*.c -lm (entry src/main.c). Hidden tests "
         "use the same flags plus -fsanitize=address,undefined.",
    "cpp": "clang++ -std=c++20 -Wall -Wextra -Werror src/*.cpp -lm (entry src/main.cpp). "
           "Hidden tests use the same flags plus -fsanitize=address,undefined.",
    "rust": "cargo build (package `solution`, edition 2021, no dependencies). Hidden tests use a "
            "debug build (overflow and bounds checks on).",
    "go": "go build (module `solution`, package main in the root). Hidden tests build with "
          "-race.",
}
RUNG_TEXT = {
    0: "You have NO compiler and NO way to run code. Tools: list_dir, search_text, read_file, "
       "write_file, edit_file, git_diff, submit. You must reason about correctness, compile "
       "errors, and memory safety by reading your own code.",
    1: "You can compile but not run. Tools: list_dir, search_text, read_file, write_file, "
       "edit_file, git_diff, compile_check, submit. compile_check returns compiler output only.",
    2: "You can compile and run tests. Tools: list_dir, search_text, read_file, write_file, "
       "edit_file, git_diff, compile_check, run_public_tests, submit. run_public_tests builds "
       "with sanitizers, runs the public example cases, and runs your own tests "
       "(C: tests/*.c, C++: tests/*.cpp, each with its own main and linked with src/ except the "
       "entry file; Rust: cargo test; Go: go test -race ./...).",
}


def build_prompt(task: str, lang: str, rung: int) -> str:
    tdir = TASKS / task
    meta = json.loads((tdir / "task.json").read_text())
    spec = (tdir / "spec.md").read_text()
    public = json.loads((tdir / "public.json").read_text())
    examples = "\n".join(
        f"Example {i + 1} stdin:\n```\n{c['stdin']}```\nExpected stdout:\n```\n{c['stdout']}```"
        for i, c in enumerate(public))
    if meta["tier"] == 3:
        job = ("The workspace holds an existing project with a reported issue. Find the cause "
               "and fix it without breaking other behavior.")
    else:
        job = ("The workspace holds a stub project. Implement the complete program described "
               "in the specification." + (" Split it over 4-6 source files." if meta["tier"] == 2
                                          else ""))
    return f"""You are solving a {LANG_NAME[lang]} programming task inside a tool sandbox.
{job}

Rules:
- Use only the bench tools. All paths are relative to the workspace root.
- {RUNG_TEXT[rung]}
- You have at most {TURN_CAP[rung]} tool calls in total. At the limit the workspace is submitted
  as it is.
- Build: {BUILD_TEXT[lang]}
- The program reads all of stdin and writes stdout. Hidden tests compare stdout exactly
  (trailing whitespace ignored) and fail on any sanitizer report, crash, or non-zero exit.
- Standard library only. Do not spawn helper agents. Call submit when you are done.

Specification:

{spec}

Public examples:

{examples}
"""


def codex_cmd(model: str, ws: Path, starter: Path, lang: str, rung: int, run_dir: Path,
              public: Path) -> list[str]:
    args = ["run", "--no-project", "python", str(HARNESS), "serve", "--workspace", str(ws),
            "--starter", str(starter), "--lang", lang, "--rung", str(rung), "--run-dir",
            str(run_dir), "--max-turns", str(TURN_CAP[rung]), "--public", str(public)]
    cmd = ["codex", "exec", "-m", model, "--skip-git-repo-check", "-s", "read-only", "--json",
           "-c", "project_doc_max_bytes=0",
           "-c", f"mcp_servers.bench.command={json.dumps(UV)}",
           "-c", 'mcp_servers.bench.default_tools_approval_mode="approve"',
           "-c", "mcp_servers.bench.tool_timeout_sec=900",
           "-c", f"mcp_servers.bench.args={json.dumps(args)}"]
    for f in DISABLED_FEATURES:
        cmd += ["--disable", f]
    return cmd + ["-"]


def _stop(proc: subprocess.Popen) -> None:
    if proc.poll() is None:
        os.killpg(proc.pid, signal.SIGTERM)
        try:
            proc.wait(timeout=15)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGKILL)
            proc.wait()


def run_once(model: str, task: str, lang: str, rung: int, run_dir: Path) -> dict:
    """One codex session. Returns a status record and writes everything into run_dir."""
    if not (CODEX_HOME / "auth.json").is_file():
        raise RuntimeError("BSCL_CODEX_HOME must hold an isolated codex home with auth.json")
    tdir = TASKS / task
    starter = tdir / lang / "starter"
    run_dir.mkdir(parents=True, exist_ok=False)
    prompt = build_prompt(task, lang, rung)
    (run_dir / "prompt.md").write_text(prompt)
    with tempfile.TemporaryDirectory(prefix="bscl-ws-") as wroot, \
            tempfile.TemporaryDirectory(prefix="bscl-cx-") as empty:
        ws = Path(wroot) / "ws"
        shutil.copytree(starter, ws, ignore=shutil.ignore_patterns("target", ".git"))
        cmd = codex_cmd(model, ws, starter, lang, rung, run_dir, tdir / "public.json")
        (run_dir / "command.json").write_text(json.dumps(cmd, indent=1))
        env = dict(os.environ, CODEX_HOME=str(CODEX_HOME))
        t0 = time.time()
        with open(run_dir / "codex_events.jsonl", "w") as out, \
                open(run_dir / "codex_stderr.txt", "w") as err:
            proc = subprocess.Popen(cmd, cwd=empty, stdin=subprocess.PIPE, stdout=out,
                                    stderr=err, env=env, text=True, start_new_session=True)
            proc.stdin.write(prompt)
            proc.stdin.close()
            ended_by = "codex_exit"
            while proc.poll() is None:
                if (run_dir / "submitted.json").exists():
                    # Let codex finish its turn so its usage event is written, within a bound.
                    try:
                        proc.wait(timeout=POST_SUBMIT_WAIT_S)
                    except subprocess.TimeoutExpired:
                        pass
                    ended_by = "submitted"
                    break
                if time.time() - t0 > HANG_LIMIT_S:
                    ended_by = "hang_limit"
                    break
                time.sleep(1)
            _stop(proc)
        if not (run_dir / "submitted.json").exists():
            shutil.copytree(ws, run_dir / "drafts" / "final", dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("target", ".git"))
    rec = {"model": model, "task": task, "lang": lang, "rung": rung, "ended_by": ended_by,
           "returncode": proc.returncode, "wall_s": round(time.time() - t0, 1)}
    rec.update(_parse_events(run_dir))
    rec["submitted"] = (run_dir / "submitted.json").exists() and json.loads(
        (run_dir / "submitted.json").read_text())["reason"] == "submit"
    rec["turn_cap_hit"] = (run_dir / "submitted.json").exists() and json.loads(
        (run_dir / "submitted.json").read_text())["reason"] == "turn_cap"
    (run_dir / "status.json").write_text(json.dumps(rec, indent=1))
    return rec


def _parse_events(run_dir: Path) -> dict:
    usage = {"input_tokens": 0, "cached_input_tokens": 0, "output_tokens": 0,
             "reasoning_output_tokens": 0}
    item_types: dict[str, int] = {}
    errors = []
    for line in (run_dir / "codex_events.jsonl").read_text().splitlines():
        try:
            ev = json.loads(line)
        except json.JSONDecodeError:
            continue
        if ev.get("type") == "turn.completed":
            for k in usage:
                usage[k] += int(ev.get("usage", {}).get(k, 0) or 0)
        if ev.get("type") in ("error", "turn.failed"):
            errors.append(json.dumps(ev)[:500])
        item = ev.get("item")
        if ev.get("type") == "item.completed" and isinstance(item, dict):
            t = item.get("type", "?")
            if t == "mcp_tool_call":
                t = f"mcp:{item.get('server')}"
            item_types[t] = item_types.get(t, 0) + 1
    stderr = (run_dir / "codex_stderr.txt").read_text(errors="replace").lower()
    rate_limited = any(m in stderr for m in RATE_LIMIT_MARKERS) or any(
        m in e.lower() for e in errors for m in RATE_LIMIT_MARKERS)
    truncated = any("max_output_tokens" in e or "incomplete" in e for e in errors)
    return {"usage": usage, "item_types": item_types, "codex_errors": errors,
            "rate_limited": rate_limited, "truncated": truncated}
