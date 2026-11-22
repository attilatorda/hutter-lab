#!/usr/bin/env python3
"""Generate markdown tables (and charts) from results/experiments/registry.jsonl.

    python scripts/analysis/report.py EXP-0002 [--chart] [--baseline-transform none]
    python scripts/analysis/report.py EXP-0003 --interactions "A" "B" "A+B" ...

For every dataset: rows = transform pipelines, columns = codecs, cells = compressed bytes and the
change relative to the baseline transform (default "none") for the same codec. Only the most
recent hlab binary's records are used for each (dataset, transform, codec) key.
"""
from __future__ import annotations

import json
import sys
from collections import OrderedDict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REGISTRY = ROOT / "results" / "experiments" / "registry.jsonl"


def load(exp_ids: list[str]) -> list[dict]:
    recs = [json.loads(l) for l in REGISTRY.read_text(encoding="utf-8").splitlines() if l.strip()]
    recs = [r for r in recs if r["experiment_id"] in exp_ids]
    latest: dict[tuple, dict] = {}
    for r in recs:  # registry is append-only; later records win
        latest[(r["dataset"], r["transform"], r["codec"])] = r
    return list(latest.values())


def table(recs: list[dict], dataset: str, baseline: str = "none") -> str:
    rows = [r for r in recs if r["dataset"] == dataset]
    if not rows:
        return ""
    transforms = list(OrderedDict.fromkeys(r["transform"] for r in rows))
    codecs = list(OrderedDict.fromkeys(r["codec"] for r in rows))
    cell = {(r["transform"], r["codec"]): r for r in rows}
    orig = rows[0]["original_bytes"]
    out = [f"**{dataset}** (original {orig:,} bytes). Cells: compressed bytes / change vs `{baseline}`.\n"]
    out.append("| transform | " + " | ".join(codecs) + " |")
    out.append("|---|" + "---:|" * len(codecs))
    for t in transforms:
        cells = []
        for c in codecs:
            r = cell.get((t, c))
            b = cell.get((baseline, c))
            if not r:
                cells.append("—")
                continue
            if not r["roundtrip_verified"]:
                cells.append("**FAILED**")
                continue
            if t == baseline or not b:
                cells.append(f"{r['compressed_bytes']:,}")
            else:
                d = r["compressed_bytes"] - b["compressed_bytes"]
                pct = 100.0 * d / b["compressed_bytes"]
                mark = "**" if d < 0 else ""
                cells.append(f"{r['compressed_bytes']:,} / {mark}{pct:+.2f}%{mark}")
        out.append(f"| `{t}` | " + " | ".join(cells) + " |")
    return "\n".join(out) + "\n"


def transformed_sizes(recs: list[dict], dataset: str) -> str:
    rows = [r for r in recs if r["dataset"] == dataset]
    seen = OrderedDict()
    for r in rows:
        seen.setdefault(r["transform"], r["transformed_bytes"])
    base = seen.get("none")
    out = [f"| transform | transformed bytes ({dataset}) | change |", "|---|---:|---:|"]
    for t, n in seen.items():
        out.append(f"| `{t}` | {n:,} | {100.0 * (n - base) / base:+.2f}% |" if base else f"| `{t}` | {n:,} | |")
    return "\n".join(out) + "\n"


def interactions(recs: list[dict], dataset: str, codec: str, a: str, b: str, ab: str, base: str = "none") -> str:
    cell = {(r["dataset"], r["transform"], r["codec"]): r["compressed_bytes"] for r in recs}
    try:
        n0, na, nb, nab = (cell[(dataset, t, codec)] for t in (base, a, b, ab))
    except KeyError:
        return ""
    da, db, dab = na - n0, nb - n0, nab - n0
    inter = dab - (da + db)
    return f"| {dataset} | {codec} | `{a}` | `{b}` | {da:+,} | {db:+,} | {dab:+,} | {inter:+,} |"


def chart(recs: list[dict], dataset: str, exp_id: str, baseline: str = "none") -> Path | None:
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        return None
    rows = [r for r in recs if r["dataset"] == dataset]
    transforms = [t for t in OrderedDict.fromkeys(r["transform"] for r in rows) if t != baseline]
    codecs = list(OrderedDict.fromkeys(r["codec"] for r in rows))
    cell = {(r["transform"], r["codec"]): r["compressed_bytes"] for r in rows}
    fig, ax = plt.subplots(figsize=(12, 0.38 * len(transforms) + 1.8))
    h = 0.8 / max(1, len(codecs))
    for k, c in enumerate(codecs):
        vals = []
        for t in transforms:
            b, v = cell.get((baseline, c)), cell.get((t, c))
            vals.append(100.0 * (v - b) / b if b and v else 0.0)
        ax.barh([i + k * h for i in range(len(transforms))], vals, height=h, label=c)
    ax.set_yticks([i + 0.4 - h / 2 for i in range(len(transforms))])
    ax.set_yticklabels(transforms, fontsize=8)
    ax.invert_yaxis()
    ax.axvline(0, color="black", linewidth=0.8)
    ax.set_xlabel(f"change in compressed size vs '{baseline}' (%)  — negative is better")
    ax.set_title(f"{exp_id}: transforms on {dataset}")
    ax.legend(fontsize=8, ncol=len(codecs), loc="lower center", bbox_to_anchor=(0.5, 1.04))
    fig.tight_layout()
    out = ROOT / "results" / "charts" / f"{exp_id}-{dataset}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out, dpi=110)
    plt.close(fig)
    return out


def main() -> None:
    args = sys.argv[1:]
    exp_ids = [a for a in args if a.startswith("EXP-")]
    baseline = "none"
    if "--baseline-transform" in args:
        baseline = args[args.index("--baseline-transform") + 1]
    recs = load(exp_ids)
    datasets = list(OrderedDict.fromkeys(r["dataset"] for r in recs))
    for ds in datasets:
        print(table(recs, ds, baseline))
        if "--sizes" in args:
            print(transformed_sizes(recs, ds))
        if "--chart" in args:
            p = chart(recs, ds, "+".join(exp_ids), baseline)
            if p:
                print(f"![{ds}]({p.relative_to(ROOT).as_posix()})\n")


if __name__ == "__main__":
    main()
