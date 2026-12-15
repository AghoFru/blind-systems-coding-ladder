"""R0/R1 isolation (no shell, no execution) and hidden-test separation."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
sys.path.insert(0, str(ROOT / "experiments"))
import harness  # noqa: E402
import run_unit  # noqa: E402

BASE = {"list_dir", "search_text", "read_file", "write_file", "edit_file", "git_diff", "submit"}
TASKS = sorted(p for p in (ROOT / "data" / "benchmark" / "tasks").iterdir()
               if (p / "task.json").is_file())
C_PROG = '#include <stdio.h>\nint main(void){puts("hi");return 0;}\n'


def rpc(proc, mid, method, params=None):
    proc.stdin.write(json.dumps({"jsonrpc": "2.0", "id": mid, "method": method,
                                 "params": params or {}}) + "\n")
    proc.stdin.flush()
    return json.loads(proc.stdout.readline())["result"]


class ServerCase(unittest.TestCase):
    """Drives the real MCP server over stdio, as codex does."""

    def start(self, rung, max_turns=25):
        self.td = tempfile.TemporaryDirectory()
        t = Path(self.td.name)
        for d in ("ws/src", "starter/src", "run"):
            (t / d).mkdir(parents=True)
        (t / "ws/src/main.c").write_text(C_PROG)
        (t / "starter/src/main.c").write_text(C_PROG)
        pub = t / "public.json"
        pub.write_text(json.dumps([{"name": "p", "stdin": "", "stdout": "hi\n"}]))
        cmd = [sys.executable, str(ROOT / "src/harness.py"), "serve", "--workspace",
               str(t / "ws"), "--starter", str(t / "starter"), "--lang", "c", "--rung",
               str(rung), "--run-dir", str(t / "run"), "--max-turns", str(max_turns),
               "--public", str(pub)]
        self.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     text=True)
        rpc(self.proc, 1, "initialize")
        self.t = t

    def tearDown(self):
        if getattr(self, "proc", None):
            self.proc.stdin.close()
            self.proc.wait(timeout=10)
            self.proc.stdout.close()
            self.td.cleanup()

    def call(self, mid, name, args=None):
        res = rpc(self.proc, mid, "tools/call", {"name": name, "arguments": args or {}})
        return res["isError"], res["content"][0]["text"]

    def tools(self):
        return {t["name"] for t in rpc(self.proc, 2, "tools/list")["tools"]}


class IsolationTest(ServerCase):
    def test_r0_tool_set_is_exactly_the_file_tools(self):
        self.start(0)
        self.assertEqual(self.tools(), BASE)
        err, text = self.call(3, "compile_check")
        self.assertTrue(err)
        self.assertIn("not available", text)
        err, _ = self.call(4, "run_public_tests")
        self.assertTrue(err)
        self.assertFalse((self.t / "run" / "transcript.jsonl").read_text().count("COMPILE"))

    def test_r1_adds_compile_only(self):
        self.start(1)
        self.assertEqual(self.tools(), BASE | {"compile_check"})
        err, text = self.call(3, "compile_check")
        self.assertFalse(err)
        self.assertIn("COMPILE OK", text)
        self.assertNotIn("hi", text.replace("COMPILE OK", ""))  # nothing was executed
        err, _ = self.call(4, "run_public_tests")
        self.assertTrue(err)

    def test_r2_runs_public_tests(self):
        self.start(2)
        self.assertEqual(self.tools(), BASE | {"compile_check", "run_public_tests"})
        err, text = self.call(3, "run_public_tests")
        self.assertFalse(err)
        self.assertIn("case p: PASS", text)

    def test_no_rung_has_a_shell_tool(self):
        for rung in harness.RUNGS:
            names = {t["name"] for t in harness.tools_for_rung(rung)}
            self.assertFalse({n for n in names if any(
                s in n for s in ("shell", "exec", "bash", "run_command"))})

    def test_paths_cannot_escape_workspace(self):
        self.start(0)
        for p in ("/etc/hosts", "../starter/src/main.c", "src/../../run/transcript.jsonl"):
            err, text = self.call(3, "read_file", {"path": p})
            self.assertTrue(err, p)
        err, _ = self.call(4, "write_file", {"path": "../escape.txt", "content": "x"})
        self.assertTrue(err)
        self.assertFalse((self.t / "escape.txt").exists())

    def test_turn_cap_autosubmits_and_snapshots(self):
        self.start(0, max_turns=3)
        self.call(3, "write_file", {"path": "src/main.c", "content": C_PROG + "\n"})
        self.call(4, "read_file", {"path": "src/main.c"})
        _, text = self.call(5, "list_dir")
        self.assertIn("Turn limit", text)
        _, text = self.call(6, "read_file", {"path": "src/main.c"})
        self.assertIn("already submitted", text)
        sub = json.loads((self.t / "run" / "submitted.json").read_text())
        self.assertEqual(sub["reason"], "turn_cap")
        self.assertTrue((self.t / "run/drafts/turn_001/src/main.c").exists())
        self.assertTrue((self.t / "run/drafts/final/src/main.c").exists())

    def test_codex_command_disables_shell_features(self):
        cmd = run_unit.codex_cmd("m", Path("/w"), Path("/s"), "c", 0, Path("/r"), Path("/p"))
        disabled = {cmd[i + 1] for i, x in enumerate(cmd) if x == "--disable"}
        self.assertTrue({"shell_tool", "unified_exec", "computer_use", "browser_use"}
                        <= disabled)
        self.assertIn("read-only", cmd)
        self.assertIn("project_doc_max_bytes=0", cmd)
        self.assertFalse(any("max_output_tokens" in x for x in cmd))


class HiddenSeparationTest(unittest.TestCase):
    def test_starters_and_prompts_hold_no_hidden_cases(self):
        self.assertEqual(len(TASKS), 12)
        for t in TASKS:
            hidden = json.loads((t / "hidden.json").read_text())
            public = json.loads((t / "public.json").read_text())
            pub_out = {c["stdout"] for c in public}
            spec = (t / "spec.md").read_text()
            # Outputs the spec already shows as worked examples are public by design.
            secret = [c["stdout"] for c in hidden
                      if c["stdout"] not in pub_out and c["stdout"] not in spec
                      and len(c["stdout"]) >= 40]
            self.assertTrue(secret, f"{t.name}: no hidden-only outputs to check")
            for lang in ("c", "cpp", "rust", "go"):
                files = [p for p in (t / lang / "starter").rglob("*")
                         if p.is_file() and "target" not in p.parts]
                self.assertFalse([p for p in files if p.name.endswith(".json")], t.name)
                blob = "".join(p.read_text(errors="replace") for p in files)
                prompt = run_unit.build_prompt(t.name, lang, 2)
                for s in secret:
                    self.assertNotIn(s, blob, f"{t.name}/{lang}: hidden output in starter")
                    self.assertNotIn(s, prompt, f"{t.name}/{lang}: hidden output in prompt")

    def test_workspace_is_outside_benchmark(self):
        ws = harness.Workspace(Path(tempfile.gettempdir()), Path(tempfile.gettempdir()))
        with self.assertRaises(harness.ToolError):
            ws.resolve(str(TASKS[0] / "hidden.json"))


if __name__ == "__main__":
    unittest.main()
