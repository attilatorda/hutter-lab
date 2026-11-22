#!/usr/bin/env python3
"""Attribute compressed size to content categories ("where do the bits go?").

    hlab costmap 22 14 enwik7 enwik7.cost          # per-byte model cost (float32 bits)
    python scripts/analysis/cost_attribution.py enwik7 enwik7.cost [--json out.json]

Every byte gets exactly one category (later rules override earlier ones, so the more specific
structure wins). Output: bytes, compressed bytes and bits/byte per category, and each category's
share of the total compressed size.
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

import numpy as np

# (name, pattern, applies_to) — applied in order; later matches overwrite earlier ones.
RULES = [
    ("prose_letters", rb"[A-Za-z]+", "text"),
    ("digits", rb"[0-9]+", "text"),
    ("space", rb" +", "text"),
    ("newline", rb"\n+", "text"),
    ("non_ascii_utf8", rb"[\x80-\xff]+", "text"),
    ("bold_italic_quotes", rb"'{2,5}", "text"),
    ("internal_link_markup", rb"\[\[|\]\]|(?<=\[\[)[^\[\]|]*\|", "text"),   # brackets + 'target|' part of piped links
    ("external_link", rb"\[https?://[^\]]*\]|https?://[^\s\]|<&]+", "text"),
    ("entity", rb"&(?:amp|quot|lt|gt|nbsp|ndash|mdash|#\d+|[a-z]+);", "text"),
    ("escaped_html_tag", rb"&lt;/?[a-zA-Z][^&]*?&gt;", "text"),
    ("template", rb"\{\{[^{}]*\}\}", "text"),
    ("heading_line", rb"(?m)^=+[^=\n]+=+ *$", "text"),
    ("category_or_interwiki", rb"\[\[(?:Category|[a-z]{2,3}(?:-[a-z]+)?):[^\]]*\]\]", "text"),
    ("table", rb"(?s)\{\|.*?\|\}", "text"),
]


def main() -> None:
    data_path, cost_path = Path(sys.argv[1]), Path(sys.argv[2])
    data = data_path.read_bytes()
    cost = np.fromfile(cost_path, dtype=np.float32)
    assert len(cost) == len(data), "cost map does not match data length"
    n = len(data)

    # Text bodies vs XML metadata
    is_text = np.zeros(n, dtype=bool)
    for m in re.finditer(rb'<text xml:space="preserve">(.*?)(?:</text>|\Z)', data, re.S):
        is_text[m.start(1):m.end(1)] = True

    names = ["xml_metadata", "other_punct"] + [r[0] for r in RULES]
    cat = np.where(is_text, 1, 0).astype(np.uint8)  # 0 = xml_metadata, 1 = other_punct (default inside text)
    for idx, (name, pat, scope) in enumerate(RULES, start=2):
        for m in re.finditer(pat, data):
            a, b = m.start(), m.end()
            seg = cat[a:b]
            mask = is_text[a:b]
            seg[mask] = idx
    total_bits = float(cost.sum(dtype=np.float64))
    rows = []
    for idx, name in enumerate(names):
        sel = cat == idx
        nb = int(sel.sum())
        bits = float(cost[sel].sum(dtype=np.float64))
        rows.append({"category": name, "bytes": nb, "compressed_bytes": round(bits / 8),
                     "bits_per_byte": round(bits / nb, 3) if nb else None,
                     "share_of_input": round(nb / n, 4), "share_of_output": round(bits / total_bits, 4)})
    rows.sort(key=lambda r: -r["compressed_bytes"])
    print(f"{data_path.name}: {n:,} bytes -> {total_bits / 8:,.0f} bytes (model cost)\n")
    print(f"| category | input bytes | % input | model bytes | % output | bits/byte |")
    print(f"|---|---:|---:|---:|---:|---:|")
    for r in rows:
        bpb = f"{r['bits_per_byte']:.3f}" if r["bits_per_byte"] is not None else "—"
        print(f"| {r['category']} | {r['bytes']:,} | {100 * r['share_of_input']:.1f}% | {r['compressed_bytes']:,} | "
              f"{100 * r['share_of_output']:.1f}% | {bpb} |")
    if "--json" in sys.argv:
        Path(sys.argv[sys.argv.index("--json") + 1]).write_text(json.dumps({"file": data_path.name, "total_bytes": total_bits / 8, "rows": rows}, indent=1))


if __name__ == "__main__":
    main()
