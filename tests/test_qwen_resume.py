"""Regression tests for the Qwen arm: a bad server response ends one unit as dropped instead of
crashing the matrix, and --resume keeps only finished, not dropped units."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
import urllib.error
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "experiments"))
import qwen_agent  # noqa: E402
import run_matrix  # noqa: E402


class BadResponseTest(unittest.TestCase):
    def _run(self, side_effect) -> dict:
        with tempfile.TemporaryDirectory() as d, \
                mock.patch.object(qwen_agent, "_post", side_effect=side_effect):
            rec = qwen_agent.run_once("qwen3.5-9b", "expr-eval", "c", 0, Path(d) / "a")
            self.assertTrue((Path(d) / "a" / "status.json").exists())
            return rec

    def test_null_body_is_dropped_not_raised(self):
        # The server returned a JSON null while it shut down, which crashed the matrix once.
        rec = self._run([None])
        self.assertEqual(rec["ended_by"], "http_error")
        self.assertTrue(run_matrix.is_dropped(rec))

    def test_connection_refused_is_dropped(self):
        rec = self._run(urllib.error.URLError("connection refused"))
        self.assertEqual(rec["ended_by"], "http_error")
        self.assertTrue(run_matrix.is_dropped(rec))


class ResumeTest(unittest.TestCase):
    def test_keeps_only_finished_not_dropped(self):
        # finished_units records attempt paths relative to ROOT, so the run stays under runs/.
        # A fresh clone has no runs/ yet, and run_matrix.py creates it the same way.
        (ROOT / "runs").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "runs") as d:
            base = Path(d)
            good = {"model": "m", "task": "t", "lang": "c", "rung": 0, "ended_by": "submitted",
                    "returncode": 0, "codex_errors": [], "truncated": False,
                    "rate_limited": False}
            bad = dict(good, lang="go", ended_by="http_error", returncode=1,
                       codex_errors=["TimeoutError"])
            for rec in (good, bad):
                a = base / "units/m/t" / rec["lang"] / "r0/attempt_1"
                a.mkdir(parents=True)
                (a / "status.json").write_text(json.dumps(rec))
            (base / "units/m/t/rust/r0/attempt_1").mkdir(parents=True)  # cut off, no status
            units = [("m", "t", lang, 0) for lang in ("c", "go", "rust", "cpp")]
            kept = run_matrix.finished_units(base, units)
            self.assertEqual([(r["lang"], r["n_attempts"]) for r in kept], [("c", 1)])


if __name__ == "__main__":
    unittest.main()
