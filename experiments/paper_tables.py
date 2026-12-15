"""LaTeX tables for the paper, generated from the benchmark files and analysis CSVs.

Usage: uv run --no-project python experiments/paper_tables.py --analysis DIR --out paper/generated
"""

from __future__ import annotations

import argparse
import csv
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TASKS = ROOT / "data" / "benchmark" / "tasks"
LANGS = ["c", "cpp", "rust", "go"]
LL = {"c": "C11", "cpp": "C++20", "rust": "Rust", "go": "Go", "all": "All"}
SRC_EXT = {".c", ".h", ".cpp", ".hpp", ".rs", ".go"}


def loc(d: Path) -> tuple[int, int]:
    """Non-blank lines that are not pure // or # comments, and source file count."""
    n, files = 0, 0
    for p in d.rglob("*"):
        if p.suffix in SRC_EXT and p.is_file() and "target" not in p.parts:
            files += 1
            for line in p.read_text(errors="replace").splitlines():
                s = line.strip()
                if s and not s.startswith("//") and not re.match(r"^/?\*", s):
                    n += 1
    return n, files


def read(d: Path, name: str) -> list[dict]:
    with open(d / name) as f:
        return list(csv.DictReader(f))


def f2(x: str) -> str:
    return "n/a" if x in ("", "nan") else f"{float(x):.2f}"


def benchmark_table() -> str:
    rows = []
    for t in sorted(TASKS.iterdir(), key=lambda p: (json.loads(
            (p / "task.json").read_text())["tier"], p.name)):
        meta = json.loads((t / "task.json").read_text())
        hidden = json.loads((t / "hidden.json").read_text())
        n_target = sum(bool(c.get("target")) for c in hidden)
        which = "starter" if meta["tier"] == 3 else "reference"
        sizes = [loc(t / lang / which) for lang in LANGS]
        cells = " & ".join(f"{n} ({k})" for n, k in sizes)
        tgt = f"{len(hidden)} ({n_target})" if meta["tier"] == 3 else str(len(hidden))
        rows.append(f"T{meta['tier']} & \\texttt{{{t.name}}} & {tgt} & {cells} \\\\")
    return ("\\begin{tabular}{llr" + "r" * 4 + "}\n\\toprule\n"
            "Tier & Task & Hidden (target) & C11 & C++20 & Rust & Go \\\\\n\\midrule\n"
            + "\n".join(rows) + "\n\\bottomrule\n\\end{tabular}\n")


def pass_table(d: Path) -> str:
    pr = read(d, "pass_rates.csv")
    models = sorted({r["model"] for r in pr} - {"all"})
    out = []
    for m in models:
        for g in ("0", "1", "2"):
            cells = []
            for lang in LANGS + ["all"]:
                r = next(x for x in pr if x["model"] == m and x["lang"] == lang
                         and x["tier"] == "all" and x["rung"] == g)
                cells.append(f"{r['k']}/{r['n']} [{f2(r['wilson_lo'])}, {f2(r['wilson_hi'])}]")
            out.append(f"\\texttt{{{m}}} & R{g} & " + " & ".join(cells) + " \\\\")
        out.append("\\midrule")
    out.pop()
    return ("\\begin{tabular}{ll" + "l" * 5 + "}\n\\toprule\nModel & Rung & "
            + " & ".join(LL[x] for x in LANGS + ["all"]) + " \\\\\n\\midrule\n"
            + "\n".join(out) + "\n\\bottomrule\n\\end{tabular}\n")


def tier_table(d: Path) -> str:
    pr = read(d, "pass_rates.csv")
    models = sorted({r["model"] for r in pr} - {"all"})
    out = []
    for m in models:
        for tier in ("1", "2", "3"):
            cells = []
            for g in ("0", "1", "2"):
                r = next(x for x in pr if x["model"] == m and x["lang"] == "all"
                         and x["tier"] == tier and x["rung"] == g)
                cells.append(f"{r['k']}/{r['n']}")
            out.append(f"\\texttt{{{m}}} & T{tier} & " + " & ".join(cells) + " \\\\")
    return ("\\begin{tabular}{llrrr}\n\\toprule\nModel & Tier & R0 & R1 & R2 \\\\\n\\midrule\n"
            + "\n".join(out) + "\n\\bottomrule\n\\end{tabular}\n")


def gains_table(d: Path) -> str:
    g = read(d, "gains.csv")
    models = sorted({r["model"] for r in g} - {"all"}) + ["all"]
    out = []
    for m in models:
        for lang in LANGS + ["all"]:
            rs = {r["measure"]: r for r in g if r["model"] == m and r["lang"] == lang}
            if not rs:
                continue
            cells = [f"{f2(rs[k]['point'])} [{f2(rs[k]['boot_lo'])}, {f2(rs[k]['boot_hi'])}]"
                     for k in ("compiler_gain_R1_minus_R0", "runtime_gain_R2_minus_R1",
                               "total_gain_R2_minus_R0")]
            name = "codex pooled" if m == "all" else f"\\texttt{{{m}}}"
            out.append(f"{name} & {LL[lang]} & " + " & ".join(cells) + " \\\\")
        out.append("\\midrule")
    out.pop()
    return ("\\begin{tabular}{lllll}\n\\toprule\nModel & Language & R1$-$R0 & R2$-$R1 & "
            "R2$-$R0 \\\\\n\\midrule\n" + "\n".join(out) + "\n\\bottomrule\n\\end{tabular}\n")


def pgc_table(d: Path) -> str:
    rows = [r for r in read(d, "pass_given_compiles.csv") if r["model"] == "all"]
    out = []
    for lang in LANGS + ["all"]:
        cells = []
        for g in ("0", "1", "2"):
            r = next(x for x in rows if x["lang"] == lang and x["rung"] == g)
            cells.append(f"{f2(r['compile_rate'])} & {r['k_pass']}/{r['n_compiled']} "
                         f"[{f2(r['boot_lo'])}, {f2(r['boot_hi'])}]")
        out.append(f"{LL[lang]} & " + " & ".join(cells) + " \\\\")
    return ("\\begin{tabular}{l" + "rl" * 3 + "}\n\\toprule\n & \\multicolumn{2}{c}{R0} & "
            "\\multicolumn{2}{c}{R1} & \\multicolumn{2}{c}{R2} \\\\\nLanguage & "
            + " & ".join(["compiles & pass $|$ compiles"] * 3) + " \\\\\n\\midrule\n"
            + "\n".join(out) + "\n\\bottomrule\n\\end{tabular}\n")


def usage_table(d: Path) -> str:
    rows = read(d, "usage.csv")
    out = [f"\\texttt{{{r['model']}}} & R{r['rung']} & {r['n']} & {float(r['mean_turns']):.1f} & "
           f"{float(r['mean_wall_s']):.0f} & {int(r['input_tokens']) / 1e6:.1f} & "
           f"{int(r['output_tokens']) / 1e3:.0f} & {r['turn_cap_hits']} & {r['no_submit']} & "
           f"{r['dropped']} \\\\" for r in rows]
    return ("\\begin{tabular}{llrrrrrrrr}\n\\toprule\nModel & Rung & Units & Turns & Wall (s) & "
            "In (M tok) & Out (k tok) & Cap hits & No submit & Dropped \\\\\n\\midrule\n"
            + "\n".join(out) + "\n\\bottomrule\n\\end{tabular}\n")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--analysis", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    d, out = ROOT / a.analysis, ROOT / a.out
    out.mkdir(parents=True, exist_ok=True)
    (out / "tab_benchmark.tex").write_text(benchmark_table())
    for name, fn in (("tab_pass", pass_table), ("tab_tier", tier_table),
                     ("tab_gains", gains_table), ("tab_pgc", pgc_table),
                     ("tab_usage", usage_table)):
        (out / f"{name}.tex").write_text(fn(d))
    print(f"wrote tables to {out}")


if __name__ == "__main__":
    main()
