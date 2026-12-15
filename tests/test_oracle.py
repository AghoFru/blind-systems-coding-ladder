"""Oracle gate: all 48 references compile warning-free and pass every case under sanitizers.

T1/T2 starters compile and fail. T3 starters pass non-target cases and fail every target case.
This test builds 96 units (several minutes).
"""

import sys
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
sys.path.insert(0, str(ROOT / "experiments"))
import check_task  # noqa: E402

TASKS = sorted(p.name for p in check_task.TASKS.iterdir() if (p / "task.json").is_file())


class OracleGateTest(unittest.TestCase):
    def test_48_of_48(self):
        self.assertEqual(len(TASKS), 12)
        units = [(t, lang) for t in TASKS for lang in ("c", "cpp", "rust", "go")]
        with ThreadPoolExecutor(max_workers=6) as ex:
            results = list(ex.map(lambda u: check_task.check_unit(*u), units))
        bad = [f"{r['task']}/{r['lang']}: {r['problems']}" for r in results if not r["ok"]]
        self.assertEqual(bad, [])
        self.assertEqual(sum(r["ok"] for r in results), 48)


if __name__ == "__main__":
    unittest.main()
