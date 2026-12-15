"""Rung-controlled tool server for the blind systems coding ladder.

One MCP stdio server gives the model the same file tools in every rung:
list_dir, search_text, read_file, write_file, edit_file, git_diff, submit.
R1 adds compile_check (compiler output only). R2 adds compile_check and run_public_tests.
No rung has a shell. Every tool call counts as one turn. At the turn cap the workspace is
auto-submitted. Every write snapshots the workspace, so drafts can be graded after the run.

Usage (started by codex as an MCP server, see experiments/run_unit.py):
  python src/harness.py serve --workspace W --starter S --lang L --rung R --run-dir D \
      --max-turns N [--public public.json]
"""

from __future__ import annotations

import argparse
import difflib
import json
import re
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import grading  # noqa: E402

RUNGS = (0, 1, 2)
MAX_READ_CHARS = 60_000
MAX_WRITE_CHARS = 400_000
MAX_SEARCH_HITS = 200
MAX_LIST_ENTRIES = 500
SKIP_DIRS = {"target", ".git"}

BASE_TOOLS = [
    {"name": "list_dir", "description": "List files and directories under a workspace path.",
     "inputSchema": {"type": "object", "properties": {"path": {"type": "string"}}}},
    {"name": "search_text",
     "description": "Search workspace files for a regular expression. Returns file:line: text.",
     "inputSchema": {"type": "object", "required": ["pattern"],
                     "properties": {"pattern": {"type": "string"}, "path": {"type": "string"}}}},
    {"name": "read_file", "description": "Read a workspace file, optionally a 1-based line range.",
     "inputSchema": {"type": "object", "required": ["path"],
                     "properties": {"path": {"type": "string"},
                                    "start_line": {"type": "integer"},
                                    "end_line": {"type": "integer"}}}},
    {"name": "write_file", "description": "Create or overwrite a workspace file.",
     "inputSchema": {"type": "object", "required": ["path", "content"],
                     "properties": {"path": {"type": "string"}, "content": {"type": "string"}}}},
    {"name": "edit_file",
     "description": "Replace one exact, unique occurrence of old_text with new_text in a file.",
     "inputSchema": {"type": "object", "required": ["path", "old_text", "new_text"],
                     "properties": {"path": {"type": "string"}, "old_text": {"type": "string"},
                                    "new_text": {"type": "string"}}}},
    {"name": "git_diff", "description": "Show a unified diff of the workspace against the start.",
     "inputSchema": {"type": "object", "properties": {}}},
    {"name": "submit", "description": "Submit the workspace as the final answer. Ends the task.",
     "inputSchema": {"type": "object", "properties": {"note": {"type": "string"}}}},
]
COMPILE_TOOL = {"name": "compile_check",
                "description": "Compile the project with the official flags. Returns compiler "
                               "output only. Nothing is executed.",
                "inputSchema": {"type": "object", "properties": {}}}
TEST_TOOL = {"name": "run_public_tests",
             "description": "Build with sanitizers (ASan+UBSan for C/C++, -race for Go, debug "
                            "checks for Rust), run the public example cases, then run your own "
                            "tests (tests/*.c|cpp, cargo test, go test -race ./...).",
             "inputSchema": {"type": "object", "properties": {}}}


def tools_for_rung(rung: int) -> list[dict]:
    if rung not in RUNGS:
        raise ValueError(f"bad rung {rung}")
    tools = list(BASE_TOOLS)
    if rung >= 1:
        tools.append(COMPILE_TOOL)
    if rung >= 2:
        tools.append(TEST_TOOL)
    return tools


class ToolError(Exception):
    pass


def _iter_files(root: Path):
    for p in sorted(root.rglob("*")):
        if any(part in SKIP_DIRS for part in p.relative_to(root).parts):
            continue
        if p.is_file():
            yield p


class Workspace:
    """All file access is confined to one directory. Hidden tests are never inside it."""

    def __init__(self, root: Path, starter: Path):
        self.root = root.resolve()
        self.starter = starter.resolve()

    def resolve(self, rel: str | None) -> Path:
        rel = (rel or ".").strip()
        if rel.startswith("/") or "\\" in rel:
            raise ToolError("paths must be relative to the workspace")
        p = (self.root / rel).resolve()
        if p != self.root and self.root not in p.parents:
            raise ToolError("path escapes the workspace")
        return p

    def list_dir(self, path: str | None) -> str:
        d = self.resolve(path)
        if not d.is_dir():
            raise ToolError(f"not a directory: {path}")
        out = []
        for p in _iter_files(d):
            out.append(f"{p.relative_to(self.root)}  ({p.stat().st_size} bytes)")
            if len(out) >= MAX_LIST_ENTRIES:
                out.append("... (truncated)")
                break
        return "\n".join(out) or "(empty)"

    def search_text(self, pattern: str, path: str | None) -> str:
        try:
            rx = re.compile(pattern)
        except re.error as e:
            raise ToolError(f"bad regex: {e}") from e
        hits = []
        for p in _iter_files(self.resolve(path)):
            try:
                lines = p.read_text(errors="replace").splitlines()
            except OSError:
                continue
            for i, line in enumerate(lines, 1):
                if rx.search(line):
                    hits.append(f"{p.relative_to(self.root)}:{i}: {line[:300]}")
                    if len(hits) >= MAX_SEARCH_HITS:
                        return "\n".join(hits + ["... (truncated)"])
        return "\n".join(hits) or "(no matches)"

    def read_file(self, path: str, start: int | None, end: int | None) -> str:
        p = self.resolve(path)
        if not p.is_file():
            raise ToolError(f"no such file: {path}")
        lines = p.read_text(errors="replace").splitlines()
        s = max(1, start or 1)
        e = min(len(lines), end or len(lines))
        body = "\n".join(f"{i}\t{lines[i - 1]}" for i in range(s, e + 1))
        if len(body) > MAX_READ_CHARS:
            body = body[:MAX_READ_CHARS] + "\n... (truncated: request a line range)"
        return body or "(empty file)"

    def write_file(self, path: str, content: str) -> str:
        if len(content) > MAX_WRITE_CHARS:
            raise ToolError("content too large")
        p = self.resolve(path)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(content)
        return f"wrote {path} ({len(content)} chars)"

    def edit_file(self, path: str, old: str, new: str) -> str:
        p = self.resolve(path)
        if not p.is_file():
            raise ToolError(f"no such file: {path}")
        text = p.read_text()
        n = text.count(old) if old else 0
        if n != 1:
            raise ToolError(f"old_text must occur exactly once, found {n}")
        p.write_text(text.replace(old, new, 1))
        return f"edited {path}"

    def git_diff(self) -> str:
        cur = {str(p.relative_to(self.root)): p for p in _iter_files(self.root)}
        base = {str(p.relative_to(self.starter)): p for p in _iter_files(self.starter)}
        chunks = []
        for rel in sorted(set(cur) | set(base)):
            a = base[rel].read_text(errors="replace").splitlines() if rel in base else []
            b = cur[rel].read_text(errors="replace").splitlines() if rel in cur else []
            chunks.extend(difflib.unified_diff(a, b, f"a/{rel}", f"b/{rel}", lineterm=""))
        out = "\n".join(chunks)
        return (out[:MAX_READ_CHARS] + "\n... (truncated)") if len(out) > MAX_READ_CHARS \
            else (out or "(no changes)")


class Session:
    def __init__(self, a: argparse.Namespace):
        self.ws = Workspace(Path(a.workspace), Path(a.starter))
        self.lang, self.rung, self.max_turns = a.lang, a.rung, a.max_turns
        self.run_dir = Path(a.run_dir)
        self.public = grading.load_cases(Path(a.public)) if a.public else []
        self.turn = 0
        self.writes = 0
        self.submitted = False
        self.tool_names = {t["name"] for t in tools_for_rung(self.rung)}
        (self.run_dir / "drafts").mkdir(parents=True, exist_ok=True)

    def log(self, rec: dict) -> None:
        with open(self.run_dir / "transcript.jsonl", "a") as f:
            f.write(json.dumps(rec) + "\n")

    def snapshot(self, label: str) -> None:
        dst = self.run_dir / "drafts" / label
        shutil.copytree(self.ws.root, dst, ignore=shutil.ignore_patterns(*SKIP_DIRS),
                        dirs_exist_ok=True)

    def finish(self, reason: str) -> None:
        self.submitted = True
        self.snapshot("final")
        (self.run_dir / "submitted.json").write_text(json.dumps(
            {"reason": reason, "turns": self.turn, "writes": self.writes, "time": time.time()}))

    def call(self, name: str, args: dict) -> str:
        if self.submitted:
            return "The task is already submitted. Stop now."
        if name not in self.tool_names:
            raise ToolError(f"tool {name} is not available")
        self.turn += 1
        result = self._dispatch(name, args)
        if name in ("write_file", "edit_file"):
            self.writes += 1
            self.snapshot(f"turn_{self.turn:03d}")
        if name == "submit":
            self.finish("submit")
        elif self.turn >= self.max_turns:
            self.finish("turn_cap")
            result += f"\n\nTurn limit ({self.max_turns}) reached. The workspace was submitted."
        else:
            result += f"\n\n[turn {self.turn}/{self.max_turns}]"
        return result

    def _dispatch(self, name: str, a: dict) -> str:
        w = self.ws
        if name == "list_dir":
            return w.list_dir(a.get("path"))
        if name == "search_text":
            return w.search_text(str(a["pattern"]), a.get("path"))
        if name == "read_file":
            return w.read_file(str(a["path"]), a.get("start_line"), a.get("end_line"))
        if name == "write_file":
            return w.write_file(str(a["path"]), str(a["content"]))
        if name == "edit_file":
            return w.edit_file(str(a["path"]), str(a["old_text"]), str(a["new_text"]))
        if name == "git_diff":
            return w.git_diff()
        if name == "submit":
            return "Submitted. Stop now."
        if name == "compile_check":
            r = grading.compile_check(w.root, self.lang)
            return ("COMPILE OK" if r.ok else "COMPILE FAILED") + "\n" + r.output
        if name == "run_public_tests":
            return self._public_tests()
        raise ToolError(f"unknown tool {name}")

    def _public_tests(self) -> str:
        g = grading.grade(self.ws.root, self.lang, self.public)
        if not g.compiled:
            return "BUILD FAILED\n" + g.build_log
        lines = []
        for case, res in zip(self.public, g.cases):
            lines.append(f"case {res.name}: {'PASS' if res.passed else 'FAIL ' + res.reason}")
            if not res.passed:
                lines.append(f"  stdin: {case['stdin'][:1500]!r}")
                lines.append(f"  expected stdout: {case['stdout'][:1500]!r}")
                if res.stderr_tail:
                    lines.append(f"  stderr: {res.stderr_tail[:1500]}")
        t = grading.run_agent_tests(self.ws.root, self.lang)
        lines.append(f"your tests: {'PASS' if t.ok else 'FAIL'}\n{t.output}")
        return "\n".join(lines)


def serve(a: argparse.Namespace) -> None:
    s = Session(a)
    out = sys.stdout
    for raw in sys.stdin:
        raw = raw.strip()
        if not raw:
            continue
        msg = json.loads(raw)
        mid, method = msg.get("id"), msg.get("method")
        if mid is None:
            continue  # notification
        if method == "initialize":
            res = {"protocolVersion": msg.get("params", {}).get("protocolVersion", "2025-06-18"),
                   "capabilities": {"tools": {}},
                   "serverInfo": {"name": "bench", "version": "1.0"}}
        elif method == "tools/list":
            res = {"tools": tools_for_rung(s.rung)}
        elif method == "tools/call":
            p = msg.get("params", {})
            name, args = p.get("name", ""), p.get("arguments") or {}
            t0 = time.time()
            try:
                text, err = s.call(name, args), False
            except (ToolError, KeyError, TypeError, ValueError) as e:
                text, err = f"error: {e}", True
            s.log({"turn": s.turn, "tool": name, "args": args, "error": err,
                   "result": text[:MAX_READ_CHARS], "t": t0, "dt": time.time() - t0})
            res = {"content": [{"type": "text", "text": text}], "isError": err}
        elif method == "ping":
            res = {}
        else:
            out.write(json.dumps({"jsonrpc": "2.0", "id": mid,
                                  "error": {"code": -32601, "message": "method not found"}})
                      + "\n")
            out.flush()
            continue
        out.write(json.dumps({"jsonrpc": "2.0", "id": mid, "result": res}) + "\n")
        out.flush()


def main() -> None:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    sv = sub.add_parser("serve")
    sv.add_argument("--workspace", required=True)
    sv.add_argument("--starter", required=True)
    sv.add_argument("--lang", required=True, choices=grading.LANGS)
    sv.add_argument("--rung", required=True, type=int, choices=RUNGS)
    sv.add_argument("--run-dir", required=True)
    sv.add_argument("--max-turns", required=True, type=int)
    sv.add_argument("--public")
    a = ap.parse_args()
    if a.rung == 2 and not a.public:
        ap.error("rung 2 needs --public")
    serve(a)


if __name__ == "__main__":
    main()
