import math
import random
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
import stats  # noqa: E402


class WilsonTest(unittest.TestCase):
    def test_known_values(self):
        # Reference values from the closed-form Wilson score interval (z = 1.96).
        lo, hi = stats.wilson(5, 10)
        self.assertAlmostEqual(lo, 0.2366, places=3)
        self.assertAlmostEqual(hi, 0.7634, places=3)
        lo, hi = stats.wilson(0, 10)
        self.assertEqual(lo, 0.0)
        self.assertAlmostEqual(hi, 0.2775, places=3)
        lo, hi = stats.wilson(10, 10)
        self.assertAlmostEqual(lo, 0.7225, places=3)
        self.assertAlmostEqual(hi, 1.0, places=12)

    def test_empty_and_invalid(self):
        self.assertTrue(all(math.isnan(x) for x in stats.wilson(0, 0)))
        with self.assertRaises(ValueError):
            stats.wilson(3, 2)


class BootstrapTest(unittest.TestCase):
    def test_constant_difference_has_zero_width(self):
        # Every task gains exactly one pass from rung 0 to rung 2: the paired CI is a point.
        clusters = {f"t{i}": [{"rung": 0, "pass": i % 2 == 0}, {"rung": 2, "pass": True}]
                    for i in range(8)}
        clusters = {k: v for k, v in clusters.items() if not v[0]["pass"]}

        def diff(rows):
            return stats.rate([r for r in rows if r["rung"] == 2]) - \
                stats.rate([r for r in rows if r["rung"] == 0])
        res = stats.cluster_bootstrap(clusters, diff, random.Random(0), n_boot=500)
        self.assertEqual(res["point"], 1.0)
        self.assertEqual(res["lo"], 1.0)
        self.assertEqual(res["hi"], 1.0)

    def test_pairing_is_kept(self):
        # Rung 0 equals rung 2 inside every task, so the paired difference is always 0 even
        # though pass rates vary a lot between tasks.
        clusters = {f"t{i}": [{"rung": 0, "pass": i < 3}, {"rung": 2, "pass": i < 3}]
                    for i in range(6)}

        def diff(rows):
            return stats.rate([r for r in rows if r["rung"] == 2]) - \
                stats.rate([r for r in rows if r["rung"] == 0])
        res = stats.cluster_bootstrap(clusters, diff, random.Random(1), n_boot=500)
        self.assertEqual((res["lo"], res["hi"]), (0.0, 0.0))

    def test_interval_covers_point_and_counts_undefined(self):
        clusters = {f"t{i}": [{"pass": i % 3 == 0}] for i in range(9)}
        res = stats.cluster_bootstrap(clusters, stats.rate, random.Random(2), n_boot=2000)
        self.assertLessEqual(res["lo"], res["point"])
        self.assertGreaterEqual(res["hi"], res["point"])
        self.assertAlmostEqual(res["point"], 1 / 3)

        def ratio(rows):
            d = sum(r["pass"] for r in rows)
            return math.nan if d == 0 else 1.0
        res = stats.cluster_bootstrap(clusters, ratio, random.Random(3), n_boot=2000)
        self.assertGreater(res["n_undefined"], 0)
        self.assertEqual(res["n_boot"], 2000)

    def test_percentile(self):
        self.assertEqual(stats.percentile([0.0, 1.0], 0.5), 0.5)
        self.assertEqual(stats.percentile([3.0], 0.975), 3.0)


if __name__ == "__main__":
    unittest.main()
