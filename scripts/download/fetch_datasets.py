#!/usr/bin/env python3
"""Download and verify the benchmark datasets used by hutter-lab.

Datasets are NOT committed to git. This script is the reproducible way to obtain them.

Usage:
    python scripts/download/fetch_datasets.py [enwik8] [enwik9] [canterbury] [all]
    python scripts/download/fetch_datasets.py --derive      # build enwik6/enwik7 subsets + json sample

Files land in benchmarks/datasets/<name>/. Each archive is extracted into its own
empty directory; member names are validated to prevent path traversal.

Official checksums (Matt Mahoney, http://mattmahoney.net/dc/textdata.html, retrieved 2026-11-22):
    enwik8  100,000,000 bytes  MD5 a1fa5ffddb56f4953e226637dabbb36a  SHA1 57b8363b814821dc9d47aa4d41f58733519076b2
    enwik9 1,000,000,000 bytes MD5 e206c3450ac99950df65bf70ef61a12d  SHA1 2996e86fb978f93cca8f566cc56998923e7fe581
"""
from __future__ import annotations

import hashlib
import json
import os
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "benchmarks" / "datasets"

DATASETS = {
    "enwik8": {
        "url": "https://mattmahoney.net/dc/enwik8.zip",
        "member": "enwik8",
        "size": 100_000_000,
        "md5": "a1fa5ffddb56f4953e226637dabbb36a",
        "sha1": "57b8363b814821dc9d47aa4d41f58733519076b2",
    },
    "enwik9": {
        "url": "https://mattmahoney.net/dc/enwik9.zip",
        "member": "enwik9",
        "size": 1_000_000_000,
        "md5": "e206c3450ac99950df65bf70ef61a12d",
        "sha1": "2996e86fb978f93cca8f566cc56998923e7fe581",
    },
    # The Canterbury corpus (Arnold & Bell, 1997): small, well-known generalisation files.
    "canterbury": {
        "url": "https://corpus.canterbury.ac.nz/resources/cantrbry.zip",
        "member": None,  # extract all
    },
}


def hashes(path: Path) -> dict:
    md5, sha1, sha256 = hashlib.md5(), hashlib.sha1(), hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(1 << 22):
            md5.update(chunk)
            sha1.update(chunk)
            sha256.update(chunk)
    return {"md5": md5.hexdigest(), "sha1": sha1.hexdigest(), "sha256": sha256.hexdigest()}


def download(url: str, dest: Path) -> None:
    if dest.exists():
        print(f"  already downloaded: {dest.name}")
        return
    tmp = dest.with_suffix(dest.suffix + ".part")
    print(f"  downloading {url}")
    req = urllib.request.Request(url, headers={"User-Agent": "hutter-lab-dataset-fetch/1.0"})
    with urllib.request.urlopen(req, timeout=120) as r, open(tmp, "wb") as f:
        total = int(r.headers.get("Content-Length") or 0)
        got = 0
        while chunk := r.read(1 << 20):
            f.write(chunk)
            got += len(chunk)
            if total and got % (32 << 20) < (1 << 20):
                print(f"    {got / total:6.1%} of {total:,} bytes", flush=True)
    tmp.rename(dest)


def safe_extract(zpath: Path, outdir: Path, only: str | None) -> None:
    with zipfile.ZipFile(zpath) as z:
        for info in z.infolist():
            name = info.filename
            if only is not None and name != only:
                continue
            p = Path(name)
            if p.is_absolute() or ".." in p.parts or ":" in name:
                raise RuntimeError(f"refusing suspicious member name {name!r}")
            target = outdir / p
            if info.is_dir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            if target.exists() and target.stat().st_size == info.file_size:
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            with z.open(info) as src, open(target, "wb") as dst:
                while chunk := src.read(1 << 22):
                    dst.write(chunk)


def fetch(name: str) -> None:
    spec = DATASETS[name]
    d = DATA / name
    d.mkdir(parents=True, exist_ok=True)
    zpath = d / Path(spec["url"]).name
    print(f"[{name}]")
    download(spec["url"], zpath)
    safe_extract(zpath, d, spec["member"])
    if spec.get("member"):
        f = d / spec["member"]
        h = hashes(f)
        size = f.stat().st_size
        ok = size == spec["size"] and h["md5"] == spec["md5"] and h["sha1"] == spec["sha1"]
        print(f"  size={size:,} md5={h['md5']} sha1={h['sha1']}\n  sha256={h['sha256']}")
        print("  VERIFIED against official checksums" if ok else "  !!! CHECKSUM MISMATCH !!!")
        (d / "checksums.json").write_text(json.dumps({"file": spec["member"], "size": size, **h, "verified": ok}, indent=2))
        if not ok:
            sys.exit(2)
    else:
        print("  extracted:", ", ".join(sorted(p.name for p in d.iterdir() if p.is_file() and p.suffix != ".zip")))


def derive() -> None:
    """Deterministic derived datasets (prefixes of enwik8 and a JSON rendering of its page metadata)."""
    src = DATA / "enwik8" / "enwik8"
    if not src.exists():
        sys.exit("enwik8 missing; run fetch first")
    out = DATA / "derived"
    out.mkdir(parents=True, exist_ok=True)
    data = src.read_bytes()
    for n, label in ((10**5, "enwik5"), (10**6, "enwik6"), (10**7, "enwik7")):
        (out / label).write_bytes(data[:n])
        print(f"  {label}: first {n:,} bytes of enwik8")
    # JSON dataset: page metadata (title/id/timestamp/contributor) from the first 10 MB, rendered as JSON lines.
    import re
    text = data[:10**7].decode("utf-8", errors="strict")
    recs = []
    for m in re.finditer(r"<page>\s*<title>(.*?)</title>\s*<id>(\d+)</id>\s*<revision>\s*<id>(\d+)</id>\s*"
                         r"<timestamp>(.*?)</timestamp>\s*<contributor>\s*(?:<username>(.*?)</username>\s*<id>(\d+)</id>|<ip>(.*?)</ip>)",
                         text, re.S):
        title, pid, rid, ts, user, uid, ip = m.groups()
        recs.append({"title": title, "id": int(pid), "revision": int(rid), "timestamp": ts,
                     "contributor": {"username": user, "id": int(uid)} if user else {"ip": ip}})
    with open(out / "enwik7-meta.json", "w", encoding="utf-8", newline="\n") as f:
        json.dump(recs, f, ensure_ascii=False, indent=1)
    print(f"  enwik7-meta.json: {len(recs)} page records")


if __name__ == "__main__":
    args = sys.argv[1:] or ["enwik8", "canterbury"]
    if "--derive" in args:
        derive()
        sys.exit(0)
    if "all" in args:
        args = list(DATASETS)
    for a in args:
        fetch(a)
