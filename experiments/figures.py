"""Paper figures from the analysis CSVs. Every number drawn comes from results/<analysis>/.

Usage: uv run --no-project --with matplotlib python experiments/figures.py --analysis DIR \
          --out paper/figures
"""

from __future__ import annotations

import argparse
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.colors import LinearSegmentedColormap  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
LANGS = ["c", "cpp", "rust", "go"]
LANG_LABEL = {"c": "C11", "cpp": "C++20", "rust": "Rust", "go": "Go", "all": "All"}
# Validated categorical slots (dataviz reference palette, light mode), fixed order.
SLOT = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17"]
TEXT, TEXT2, GRID = "#191919", "#666666", "#e5e5e5"
SEQ = LinearSegmentedColormap.from_list("blue", ["#f4f8fd", "#9dc8f7", "#257de0", "#0e3d7e"])
RUNG_LABEL = {0: "R0 Blind", 1: "R1 Compiler", 2: "R2 Full"}

plt.rcParams.update({"font.size": 8, "axes.edgecolor": TEXT2, "axes.labelcolor": TEXT,
                     "xtick.color": TEXT2, "ytick.color": TEXT2, "font.family": "DejaVu Sans",
                     "axes.spines.top": False, "axes.spines.right": False,
                     "pdf.fonttype": 42})


def read(d: Path, name: str) -> list[dict]:
    with open(d / name) as f:
        return list(csv.DictReader(f))


def fnum(x: str) -> float:
    return float(x) if x not in ("", "nan") else float("nan")


def _models(rows: list[dict]) -> list[str]:
    return sorted({r["model"] for r in rows} - {"all"})


def heatmap(d: Path, out: Path) -> None:
    """Rows: model x language. Columns: tier x rung pass rates, then FIR per tier."""
    pr = read(d, "pass_rates.csv")
    fir = read(d, "fir.csv")
    models = _models(pr)
    cols = [(t, g) for t in ("1", "2", "3") for g in ("0", "1", "2")]
    fir_cols = ["1", "2", "3", "all"]
    fig, axes = plt.subplots(len(models), 2, figsize=(7.2, 1.55 * len(models) + 0.4),
                             gridspec_kw={"width_ratios": [9, 4]}, constrained_layout=True,
                             squeeze=False)
    for mi, m in enumerate(models):
        pv = {(r["lang"], r["tier"], r["rung"]): fnum(r["rate"]) for r in pr if r["model"] == m}
        fv = {(r["lang"], r["tier"]): fnum(r["fir"]) for r in fir if r["model"] == m}
        for ax, grid, labels in (
                (axes[mi][0], [[pv.get((lang, t, g), float("nan")) for t, g in cols]
                               for lang in LANGS], [f"T{t}\nR{g}" for t, g in cols]),
                (axes[mi][1], [[fv.get((lang, t), float("nan")) for t in fir_cols]
                               for lang in LANGS], ["FIR\nT1", "FIR\nT2", "FIR\nT3",
                                                    "FIR\nall"])):
            ax.imshow(grid, cmap=SEQ, vmin=0, vmax=1, aspect="auto")
            for i, row in enumerate(grid):
                for j, v in enumerate(row):
                    ax.text(j, i, "n/a" if v != v else f"{v:.2f}", ha="center", va="center",
                            fontsize=6, color="white" if v == v and v > 0.6 else TEXT)
            ax.set_xticks(range(len(labels)), labels, fontsize=6)
            ax.set_yticks(range(4), [LANG_LABEL[x] for x in LANGS], fontsize=7)
            ax.tick_params(length=0)
            for s in ax.spines.values():
                s.set_visible(False)
        ntask = {t: next(r["n"] for r in pr if r["model"] == m and r["lang"] == "c"
                         and r["tier"] == t and r["rung"] == "0") for t in ("1", "2", "3")}
        axes[mi][0].set_title(f"{m}: hidden-test pass rate (tasks per tier: T1 {ntask['1']}, "
                              f"T2 {ntask['2']}, T3 {ntask['3']})", fontsize=7, color=TEXT,
                              loc="left")
        axes[mi][1].set_title("FIR = R0 / R2", fontsize=7, color=TEXT, loc="left")
    fig.savefig(out / "fig_heatmap.pdf")
    plt.close(fig)


def gains(d: Path, out: Path) -> None:
    """Diverging stacked bars: signed compiler and runtime gains stack away from zero."""
    g = read(d, "gains.csv")
    models = _models(g)
    fig, axes = plt.subplots(1, len(models), figsize=(7.2, 2.5), constrained_layout=True,
                             sharey=True, squeeze=False)
    langs = LANGS + ["all"]
    for ax, m in zip(axes[0], models):
        rows = {(r["lang"], r["measure"]): r for r in g if r["model"] == m}
        for i, lang in enumerate(langs):
            cg = fnum(rows[(lang, "compiler_gain_R1_minus_R0")]["point"])
            rg = fnum(rows[(lang, "runtime_gain_R2_minus_R1")]["point"])
            pos, neg = 0.0, 0.0
            for v, color in ((cg, SLOT[0]), (rg, SLOT[1])):
                if v >= 0:
                    ax.bar(i, v, bottom=pos, color=color, width=0.62, edgecolor="white",
                           linewidth=1)
                    pos += v
                else:
                    ax.bar(i, v, bottom=neg, color=color, width=0.62, edgecolor="white",
                           linewidth=1)
                    neg += v
            ax.plot(i, cg + rg, marker="D", color=TEXT, markersize=3.5, zorder=5)
            ax.text(i, pos + 0.02, f"{cg:+.2f}\n{rg:+.2f}", ha="center", va="bottom",
                    fontsize=5.5, color=TEXT)
        ax.axhline(0, color=TEXT2, lw=0.8)
        ax.set_xticks(range(len(langs)), [LANG_LABEL[x] for x in langs], fontsize=6.5)
        ax.set_ylim(-0.45, 0.6)
        ax.set_title(m, fontsize=7, color=TEXT)
        ax.yaxis.grid(True, color=GRID)
        ax.set_axisbelow(True)
    axes[0][0].set_ylabel("Change in pass rate")
    fig.legend(handles=[plt.Rectangle((0, 0), 1, 1, color=SLOT[0]),
                        plt.Rectangle((0, 0), 1, 1, color=SLOT[1]),
                        plt.Line2D([], [], marker="D", color=TEXT, lw=0, markersize=4)],
               labels=["compiler gain R1$-$R0 (upper number)",
                       "runtime gain R2$-$R1 (lower number)", "total R2$-$R0"],
               fontsize=6, frameon=False, loc="outside lower center", ncol=3)
    fig.savefig(out / "fig_gains.pdf")
    plt.close(fig)


def pass_given_compiles(d: Path, out: Path) -> None:
    # model "all" is the pool of models that ran every unit (the two codex models here).
    rows = [r for r in read(d, "pass_given_compiles.csv") if r["model"] == "all"]
    fig, ax = plt.subplots(figsize=(3.5, 2.4), constrained_layout=True)
    w = 0.26
    for k, g in enumerate(("0", "1", "2")):
        for i, lang in enumerate(LANGS):
            r = next(x for x in rows if x["lang"] == lang and x["rung"] == g)
            p, lo, hi = fnum(r["p_pass_given_compiles"]), fnum(r["boot_lo"]), \
                fnum(r["boot_hi"])
            x = i + (k - 1) * w
            ax.bar(x, p, width=w - 0.03, color=SLOT[k], edgecolor="white", linewidth=1)
            ax.errorbar(x, p, yerr=[[p - lo], [hi - p]], color=TEXT2, capsize=1.5, lw=0.8)
    ax.set_xticks(range(4), [LANG_LABEL[x] for x in LANGS])
    ax.set_ylim(0, 1.05)
    ax.set_ylabel("P(pass | compiles)")
    ax.yaxis.grid(True, color=GRID)
    ax.set_axisbelow(True)
    ax.legend(handles=[plt.Rectangle((0, 0), 1, 1, color=SLOT[k]) for k in range(3)],
              labels=[RUNG_LABEL[k] for k in range(3)], fontsize=6, frameon=False,
              loc="lower right")
    fig.savefig(out / "fig_pass_given_compiles.pdf")
    plt.close(fig)


CATS = ["compile_error", "sanitizer_memory_or_race", "wrong_localization", "logic_edge_case",
        "incomplete_submission"]
CAT_LABEL = {"compile_error": "compile error", "sanitizer_memory_or_race": "sanitizer/race/panic",
             "wrong_localization": "wrong localization (T3)",
             "logic_edge_case": "logic/edge case", "incomplete_submission": "incomplete"}


def taxonomy(d: Path, out: Path) -> None:
    allrows = [r for r in read(d, "taxonomy.csv") if r["tier"] == "all" and r["lang"] != "all"]
    models = sorted({r["model"] for r in allrows})
    fig, axes = plt.subplots(len(models), 1, figsize=(7.2, 1.5 * len(models) + 0.5),
                             constrained_layout=True, sharey=True, squeeze=False)
    for ax, m in zip(axes[:, 0], models):
        rows = [r for r in allrows if r["model"] == m]
        labels, x = [], 0
        for lang in LANGS:
            for g in ("0", "1", "2"):
                r = next(z for z in rows if z["lang"] == lang and z["rung"] == g)
                n, bottom = int(r["n"]), 0.0
                for c, cat in enumerate(CATS):
                    v = int(r[cat]) / n
                    ax.bar(x, v, bottom=bottom, color=SLOT[c], width=0.75,
                           edgecolor="white", linewidth=1)
                    bottom += v
                labels.append(f"{LANG_LABEL[lang]} R{g}")
                x += 1
            x += 0.5
        pos = [i + 0.5 * (i // 3) for i in range(len(labels))]
        ax.set_xticks(pos, labels, fontsize=5.5, rotation=45, ha="right")
        ax.set_ylim(0, 1)
        ax.set_title(f"{m} (n per bar = {rows[0]['n']})", fontsize=7, color=TEXT, loc="left")
        ax.yaxis.grid(True, color=GRID)
        ax.set_axisbelow(True)
    fig.supylabel("Share of units that fail", fontsize=7)
    fig.legend(handles=[plt.Rectangle((0, 0), 1, 1, color=SLOT[c]) for c in range(len(CATS))],
               labels=[CAT_LABEL[c] for c in CATS], fontsize=6, frameon=False, ncol=5,
               loc="outside upper center")
    fig.savefig(out / "fig_taxonomy.pdf")
    plt.close(fig)


def transitions(d: Path, out: Path) -> None:
    rows = [r for r in read(d, "draft_transitions.csv") if r["lang"] == "all"
            and r["model"] != "all"]
    fig, axes = plt.subplots(1, len(rows), figsize=(2.0 * len(rows), 1.9),
                             constrained_layout=True, squeeze=False)
    for ax, r in zip(axes[0], rows):
        m = [[int(r["fail_to_fail"]), int(r["fail_to_pass"])],
             [int(r["pass_to_fail"]), int(r["pass_to_pass"])]]
        n = max(1, int(r["n"]))
        ax.imshow([[v / n for v in row] for row in m], cmap=SEQ, vmin=0, vmax=1)
        for i in range(2):
            for j in range(2):
                ax.text(j, i, str(m[i][j]), ha="center", va="center", fontsize=8,
                        color="white" if m[i][j] / n > 0.6 else TEXT)
        ax.set_xticks([0, 1], ["final\nfail", "final\npass"], fontsize=6)
        ax.set_yticks([0, 1], ["draft 1\nfail", "draft 1\npass"], fontsize=6)
        ax.set_title(f"{r['model']} (n={n})", fontsize=7, color=TEXT)
        ax.tick_params(length=0)
        for s in ax.spines.values():
            s.set_visible(False)
    fig.savefig(out / "fig_transitions.pdf")
    plt.close(fig)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--analysis", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    d, out = ROOT / a.analysis, ROOT / a.out
    out.mkdir(parents=True, exist_ok=True)
    for f in (heatmap, gains, pass_given_compiles, taxonomy, transitions):
        f(d, out)
    print(f"wrote figures to {out}")


if __name__ == "__main__":
    main()
