#!/usr/bin/env python3
"""Large Text Compression Benchmark style run: compress and decompress as separate processes,
measure wall time and peak memory of each, verify the output by SHA-256.

    python -I scripts/benchmark/ltcb_run.py <dataset-file> "<pipeline-spec>" <codec> <label>

Writes results/ltcb/<label>.json. The archive is kept in build/ltcb/<label>.hl.
"""
from __future__ import annotations

import hashlib
import json
import os
import platform
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts" / "benchmark"))
from hlab_bench import HLAB, peak_memory_of, sha256_file  # noqa: E402


def timed(argv: list[str]) -> tuple[float, int]:
    t0 = time.perf_counter()
    proc = subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    out, err = proc.communicate()
    dt = time.perf_counter() - t0
    mem = peak_memory_of(proc)
    if proc.returncode != 0:
        raise RuntimeError(f"{argv} failed: {err.decode(errors='replace')}")
    return dt, mem


def main() -> None:
    src, spec, codec, label = Path(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
    out_dir = ROOT / "build" / "ltcb"
    out_dir.mkdir(parents=True, exist_ok=True)
    archive = out_dir / f"{label}.hl"
    restored = out_dir / f"{label}.out"
    print(f"[{label}] packing {src.name} with {spec} + {codec}", flush=True)
    c_time, c_mem = timed([str(HLAB), "pack", spec, codec, str(src), str(archive)])
    print(f"[{label}] archive {archive.stat().st_size:,} bytes in {c_time:,.0f} s, peak {c_mem / 2**20:,.0f} MiB", flush=True)
    d_time, d_mem = timed([str(HLAB), "unpack", str(archive), str(restored)])
    ok = sha256_file(restored) == sha256_file(src)
    print(f"[{label}] unpacked in {d_time:,.0f} s, peak {d_mem / 2**20:,.0f} MiB, verified={ok}", flush=True)
    rec = {"label": label, "input": src.name, "input_bytes": src.stat().st_size, "pipeline": spec, "codec": codec,
           "archive_bytes": archive.stat().st_size, "compress_seconds": round(c_time, 1),
           "decompress_seconds": round(d_time, 1), "compress_peak_bytes": c_mem, "decompress_peak_bytes": d_mem,
           "sha256_verified": ok, "hlab_binary_sha256": sha256_file(HLAB)[:12],
           "machine": f"{platform.processor()} | {platform.platform()}",
           "timestamp": time.strftime("%Y-%m-%dT%H:%M:%S")}
    res = ROOT / "results" / "ltcb"
    res.mkdir(parents=True, exist_ok=True)
    (res / f"{label}.json").write_text(json.dumps(rec, indent=2), encoding="utf-8")
    if ok:
        restored.unlink()  # keep the archive, drop the 1 GB copy
    sys.exit(0 if ok else 3)


if __name__ == "__main__":
    main()
