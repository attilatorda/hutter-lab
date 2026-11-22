#!/usr/bin/env python3
"""Structural census of an enwik file (Phase 0, "understand the benchmark").

    python -I scripts/analysis/enwik_structure.py benchmarks/datasets/enwik8/enwik8 [--json out.json]

Reports how the bytes split between XML page metadata and article text, and how much of the text
is wiki markup of each kind. All counts are exact byte counts over the whole file (overlapping
categories are reported separately, not summed).
"""
from __future__ import annotations

import json
import re
import sys
from collections import Counter
from pathlib import Path


def main() -> None:
    path = Path(sys.argv[1])
    data = path.read_bytes()
    n = len(data)
    res: dict = {"file": path.name, "bytes": n}

    pages = data.count(b"<page>")
    redirects = len(re.findall(rb"<text xml:space=\"preserve\">#REDIRECT", data, re.I))
    res["pages"] = pages
    res["redirect_pages"] = redirects

    # Split into <text ...>...</text> bodies vs everything else (metadata + XML structure)
    text_bytes = 0
    bodies = []
    for m in re.finditer(rb"<text xml:space=\"preserve\">(.*?)</text>", data, re.S):
        text_bytes += len(m.group(1))
        bodies.append(m.group(1))
    # an unterminated final body (file is a prefix of the dump)
    last_open = data.rfind(b'<text xml:space="preserve">')
    last_close = data.rfind(b"</text>")
    if last_open > last_close:
        tail = data[last_open + len(b'<text xml:space="preserve">'):]
        text_bytes += len(tail)
        bodies.append(tail)
    res["text_body_bytes"] = text_bytes
    res["non_text_bytes"] = n - text_bytes
    body = b"\n".join(bodies)

    def tot(pattern: bytes, src: bytes = body, flags=0) -> dict:
        ms = list(re.finditer(pattern, src, flags))
        return {"count": len(ms), "bytes": sum(len(m.group(0)) for m in ms)}

    cats = {
        "internal_links [[...]]": rb"\[\[[^\[\]]*\]\]",
        "external_links [http...]": rb"\[https?://[^\]\s]*[^\]]*\]",
        "bare_urls": rb"https?://[^\s\]\|<&]+",
        "templates {{...}} (non-nested)": rb"\{\{[^{}]*\}\}",
        "tables {| ... |}": rb"\{\|.*?\|\}",
        "html_entities &...;": rb"&[a-z]+;|&#\d+;",
        "escaped_tags &lt;...&gt;": rb"&lt;/?[a-zA-Z][^&]*?&gt;",
        "ref_blocks &lt;ref&gt;...&lt;/ref&gt;": rb"&lt;ref(?:\s[^&]*)?&gt;(?:(?!&lt;/?ref).){0,4000}?&lt;/ref&gt;",
        "headings ==...==": rb"(?m)^=+[^=\n]+=+ *$",
        "bold/italic quotes '' '''": rb"'{2,5}",
        "category_links": rb"\[\[Category:[^\]]*\]\]",
        "interlanguage_links": rb"(?m)^\[\[[a-z]{2,3}(?:-[a-z]+)?:[^\]]*\]\]$",
        "numbers": rb"\d+(?:[.,]\d+)*",
        "years (1000-2099)": rb"\b(?:1\d{3}|20\d{2})\b",
        "non_ascii_bytes": rb"[\x80-\xff]+",
        "list_items (lines starting * or #)": rb"(?m)^[*#:;]+[^\n]*",
    }
    res["text_categories"] = {k: tot(v, flags=re.S) for k, v in cats.items()}

    # Metadata fields
    meta = {
        "title": rb"<title>[^<]*</title>", "id_elements (page+revision+contributor)": rb"<id>\d+</id>", "timestamp": rb"<timestamp>[^<]*</timestamp>",
        "username": rb"<username>[^<]*</username>", "ip": rb"<ip>[^<]*</ip>", "comment": rb"<comment>[^<]*</comment>",
        "minor": rb"<minor />",
    }
    res["metadata_fields"] = {k: tot(v, data) for k, v in meta.items()}

    # Line-start indentation spectrum (XML structure)
    indent = Counter(len(m.group(1)) for m in re.finditer(rb"\n( +)<", data))
    res["xml_indent_depths"] = dict(sorted(indent.items()))

    # Case statistics over the text bodies
    words = re.findall(rb"[A-Za-z]+", body)
    res["text_words"] = len(words)
    res["text_words_capitalized"] = sum(1 for w in words if len(w) > 1 and w[:1].isupper() and w[1:].islower())
    res["text_words_allcaps"] = sum(1 for w in words if len(w) > 1 and w.isupper())
    # Most frequent 2-byte contexts preceding a capitalised word
    ctx = Counter()
    for m in re.finditer(rb"(?<=(..))[A-Z][a-z]", body, re.S):
        ctx[m.group(1)] += 1
    res["top_contexts_before_capital"] = [(k.decode("latin-1"), v) for k, v in ctx.most_common(20)]

    out = json.dumps(res, indent=1)
    if "--json" in sys.argv:
        Path(sys.argv[sys.argv.index("--json") + 1]).write_text(out, encoding="utf-8")
    print(out)


if __name__ == "__main__":
    main()
