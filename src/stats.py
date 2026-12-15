"""Wilson intervals and paired task-cluster bootstrap. Pure functions, seeded RNG passed in."""

from __future__ import annotations

import math
import random
from collections.abc import Callable, Sequence

Z95 = 1.959963984540054
N_BOOT = 10_000


def wilson(k: int, n: int, z: float = Z95) -> tuple[float, float]:
    """Wilson score interval for k successes in n trials. (nan, nan) when n == 0."""
    if n < 0 or not 0 <= k <= n:
        raise ValueError(f"bad counts k={k} n={n}")
    if n == 0:
        return (math.nan, math.nan)
    p = k / n
    den = 1 + z * z / n
    centre = (p + z * z / (2 * n)) / den
    half = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / den
    return (max(0.0, centre - half), min(1.0, centre + half))


def percentile(sorted_vals: Sequence[float], q: float) -> float:
    """Linear-interpolated percentile of an already sorted list, q in [0, 1]."""
    if not sorted_vals:
        return math.nan
    pos = q * (len(sorted_vals) - 1)
    lo, hi = math.floor(pos), math.ceil(pos)
    return sorted_vals[lo] + (sorted_vals[hi] - sorted_vals[lo]) * (pos - lo)


def cluster_bootstrap(clusters: dict[str, list[dict]], stat: Callable[[list[dict]], float],
                      rng: random.Random, n_boot: int = N_BOOT) -> dict:
    """Paired bootstrap over clusters (tasks).

    Each resample draws task ids with replacement and keeps every row of a drawn task, so all
    rungs, languages, and models of one task stay paired. stat returns nan when undefined (for
    example a ratio with a zero denominator); such resamples are counted and excluded.
    """
    keys = sorted(clusters)
    if not keys:
        raise ValueError("no clusters")
    point = stat([r for k in keys for r in clusters[k]])
    vals, undefined = [], 0
    for _ in range(n_boot):
        rows = [r for k in (rng.choice(keys) for _ in keys) for r in clusters[k]]
        v = stat(rows)
        if math.isnan(v):
            undefined += 1
        else:
            vals.append(v)
    vals.sort()
    return {"point": point, "lo": percentile(vals, 0.025), "hi": percentile(vals, 0.975),
            "n_boot": n_boot, "n_undefined": undefined}


def rate(rows: list[dict], key: str = "pass") -> float:
    return sum(bool(r[key]) for r in rows) / len(rows) if rows else math.nan
