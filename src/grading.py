"""Build and grade one unit directory against I/O cases. Pure stdlib.

The same build commands serve the oracle gate, the R1/R2 tools, and the post-submit hidden run,
so every rung and the oracle are judged by one implementation.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import tempfile
from dataclasses import asdict, dataclass, field
from pathlib import Path

LANGS = ("c", "cpp", "rust", "go")
CASE_TIMEOUT_S = 10
BUILD_TIMEOUT_S = 300
MAX_LOG_CHARS = 20_000
SAN_FLAGS = ["-g", "-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
             "-fno-omit-frame-pointer"]
SAN_PATTERN = re.compile(
    r"(ERROR: AddressSanitizer|runtime error:|ERROR: LeakSanitizer|WARNING: DATA RACE|"
    r"UndefinedBehaviorSanitizer|panicked at|SUMMARY: AddressSanitizer|fatal error: )")
CARGO = os.environ.get("BSCL_CARGO", "cargo")


@dataclass
class CmdResult:
    ok: bool
    output: str
    timed_out: bool = False


@dataclass
class CaseResult:
    name: str
    passed: bool
    target: bool
    reason: str  # pass | wrong_output | crash | sanitizer | timeout
    stderr_tail: str = ""


@dataclass
class GradeResult:
    compiled: bool
    build_log: str
    cases: list[CaseResult] = field(default_factory=list)

    @property
    def passed(self) -> bool:
        return self.compiled and bool(self.cases) and all(c.passed for c in self.cases)

    def to_json(self) -> dict:
        d = asdict(self)
        d["passed"] = self.passed
        return d


def _env() -> dict:
    env = dict(os.environ)
    env.setdefault("CARGO_TERM_COLOR", "never")
    env["ASAN_OPTIONS"] = "detect_leaks=0:abort_on_error=0:halt_on_error=1"
    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    env["GOFLAGS"] = "-mod=mod"
    env["GOTOOLCHAIN"] = "local"
    return env


def run_cmd(cmd: list[str], cwd: Path, timeout_s: int = BUILD_TIMEOUT_S,
            stdin: str | None = None) -> CmdResult:
    try:
        p = subprocess.run(cmd, cwd=cwd, input=stdin, capture_output=True, text=True,
                           timeout=timeout_s, env=_env(), errors="replace")
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or "") + (e.stderr or "") if isinstance(e.stdout, str) else ""
        return CmdResult(False, out[-MAX_LOG_CHARS:], timed_out=True)
    return CmdResult(p.returncode == 0, (p.stdout + p.stderr)[-MAX_LOG_CHARS:])


def _sources(unit: Path, lang: str) -> tuple[list[str], str]:
    ext = "c" if lang == "c" else "cpp"
    files = sorted(str(p.relative_to(unit)) for p in (unit / "src").glob(f"*.{ext}"))
    return files, f"src/main.{ext}"


def _cc(lang: str) -> list[str]:
    return ["clang", "-std=c11"] if lang == "c" else ["clang++", "-std=c++20"]


WARN = ["-Wall", "-Wextra", "-Werror"]


def compile_check(unit: Path, lang: str) -> CmdResult:
    """R1 tool: compiler diagnostics only, no binary is run."""
    if lang in ("c", "cpp"):
        files, _ = _sources(unit, lang)
        if not files:
            return CmdResult(False, "no source files found in src/")
        with tempfile.TemporaryDirectory() as td:
            r = run_cmd(_cc(lang) + WARN + files + ["-lm", "-o", str(Path(td) / "prog")], unit)
        return r
    if lang == "rust":
        return run_cmd([CARGO, "check", "--quiet", "--offline"], unit)
    return run_cmd(["go", "build", "-o", os.devnull, "./..."], unit)


def build_sanitized(unit: Path, lang: str, out_bin: Path) -> CmdResult:
    """Hidden-test build: ASan+UBSan for C/C++, -race for Go, debug checks for Rust."""
    if lang in ("c", "cpp"):
        files, _ = _sources(unit, lang)
        if not files:
            return CmdResult(False, "no source files found in src/")
        return run_cmd(_cc(lang) + WARN + SAN_FLAGS + files + ["-lm", "-o", str(out_bin)], unit)
    if lang == "rust":
        tgt = out_bin.parent / "cargo-target"
        r = run_cmd([CARGO, "build", "--quiet", "--offline", "--target-dir", str(tgt)], unit)
        if r.ok:
            shutil.copy2(tgt / "debug" / "solution", out_bin)
        return r
    return run_cmd(["go", "build", "-race", "-o", str(out_bin), "."], unit)


def _norm(s: str) -> str:
    lines = [ln.rstrip() for ln in s.replace("\r\n", "\n").split("\n")]
    while lines and lines[-1] == "":
        lines.pop()
    return "\n".join(lines)


def run_case(binary: Path, case: dict) -> CaseResult:
    target = bool(case.get("target", False))
    try:
        p = subprocess.run([str(binary)], input=case["stdin"], capture_output=True, text=True,
                           timeout=CASE_TIMEOUT_S, env=_env(), errors="replace")
    except subprocess.TimeoutExpired:
        return CaseResult(case["name"], False, target, "timeout")
    tail = p.stderr[-2000:]
    if SAN_PATTERN.search(p.stderr):
        return CaseResult(case["name"], False, target, "sanitizer", tail)
    if p.returncode != 0:
        return CaseResult(case["name"], False, target, "crash", tail)
    if _norm(p.stdout) != _norm(case["stdout"]):
        return CaseResult(case["name"], False, target, "wrong_output", tail)
    return CaseResult(case["name"], True, target, "pass")


def load_cases(path: Path) -> list[dict]:
    cases = json.loads(path.read_text())
    if not isinstance(cases, list) or not cases:
        raise ValueError(f"{path}: expected a non-empty JSON list")
    for c in cases:
        if not isinstance(c, dict) or not {"name", "stdin", "stdout"} <= c.keys():
            raise ValueError(f"{path}: malformed case {c!r:.200}")
    return cases


def grade(unit: Path, lang: str, cases: list[dict]) -> GradeResult:
    """Copy the unit to a scratch dir, build with sanitizers, run every case."""
    if lang not in LANGS:
        raise ValueError(f"unknown language {lang}")
    with tempfile.TemporaryDirectory(prefix="bscl-grade-") as td:
        work = Path(td) / "unit"
        shutil.copytree(unit, work, ignore=shutil.ignore_patterns("target", ".git"))
        binary = Path(td) / "prog"
        b = build_sanitized(work, lang, binary)
        if not b.ok:
            return GradeResult(False, b.output)
        return GradeResult(True, b.output, [run_case(binary, c) for c in cases])


def run_agent_tests(unit: Path, lang: str) -> CmdResult:
    """R2: model-written tests, with sanitizers or -race."""
    if lang in ("c", "cpp"):
        ext = "c" if lang == "c" else "cpp"
        tests = sorted((unit / "tests").glob(f"*.{ext}")) if (unit / "tests").is_dir() else []
        if not tests:
            return CmdResult(True, "no model-written tests found in tests/")
        files, entry = _sources(unit, lang)
        lib = [f for f in files if f != entry]
        logs, ok = [], True
        with tempfile.TemporaryDirectory() as td:
            for t in tests:
                exe = Path(td) / t.stem
                rel = str(t.relative_to(unit))
                b = run_cmd(_cc(lang) + WARN + SAN_FLAGS + ["-Isrc", rel] + lib
                            + ["-lm", "-o", str(exe)], unit)
                if not b.ok:
                    ok = False
                    logs.append(f"== {rel}: build failed\n{b.output}")
                    continue
                r = run_cmd([str(exe)], unit, timeout_s=60)
                ok = ok and r.ok
                logs.append(f"== {rel}: {'PASS' if r.ok else 'FAIL'}\n{r.output}")
        return CmdResult(ok, "\n".join(logs)[-MAX_LOG_CHARS:])
    if lang == "rust":
        return run_cmd([CARGO, "test", "--quiet", "--offline"], unit)
    return run_cmd(["go", "test", "-race", "./..."], unit)
