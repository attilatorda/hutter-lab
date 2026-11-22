#!/usr/bin/env python3
"""Experiment runner for hutter-lab.

Runs a matrix  datasets x transform pipelines x codecs  described by an experiment JSON file,
verifies every round trip byte-for-byte (SHA-256), and appends one record per run to
results/experiments/registry.jsonl.

    python scripts/benchmark/hlab_bench.py experiments/transformations/EXP-0002.json [--force] [--jobs N]

With --jobs N, runs execute in N parallel processes: sizes are unaffected, timings are inflated by
CPU sharing (each record stores `parallel_jobs`).

Codecs:
  internal (run inside `hlab bench`, verified in-process):  store huff0 ac0 ac1 ac2 cm[:bits]
  external (transform via `hlab encode`, then the tool):     gzip bzip2 xz brotli

Every record carries the SHA-256 prefix of the hlab binary, so results from different code
versions are never silently mixed; re-running with the same binary reuses cached records.
"""
from __future__ import annotations

import ctypes
import hashlib
import json
import os
import random
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HLAB = ROOT / "build" / ("hlab.exe" if os.name == "nt" else "hlab")
REGISTRY = ROOT / "results" / "experiments" / "registry.jsonl"
TMP = ROOT / "build" / "tmp"
DS = ROOT / "benchmarks" / "datasets"

DATASETS = {
    # Hutter-specific (enwik prefixes)
    "enwik5": DS / "derived" / "enwik5",
    "enwik6": DS / "derived" / "enwik6",
    "enwik7": DS / "derived" / "enwik7",
    "enwik8": DS / "enwik8" / "enwik8",
    "enwik9": DS / "enwik9" / "enwik9",
    # Generalisation set
    "alice29": DS / "canterbury" / "alice29.txt",     # English prose (fiction)
    "lcet10": DS / "canterbury" / "lcet10.txt",       # English prose (technical)
    "plrabn12": DS / "canterbury" / "plrabn12.txt",   # English poetry
    "cp.html": DS / "canterbury" / "cp.html",         # HTML
    "fields.c": DS / "canterbury" / "fields.c",       # C source
    "xargs.1": DS / "canterbury" / "xargs.1",         # troff
    "kennedy.xls": DS / "canterbury" / "kennedy.xls", # binary spreadsheet
    "json": DS / "derived" / "enwik7-meta.json",      # JSON (derived from enwik7 metadata)
    "random1m": DS / "derived" / "random1m",          # incompressible (seeded PRNG)
    "artificial": DS / "derived" / "artificial",      # small artificial strings, concatenated
}

EXTERNAL = {
    # name: (compress argv, decompress argv)  -- both read stdin, write stdout
    "gzip": (["gzip", "-9", "-n", "-c"], ["gzip", "-d", "-c"]),
    "bzip2": (["bzip2", "-9", "-c"], ["bzip2", "-d", "-c"]),
    "xz": (["xz", "-9e", "-T1", "-c"], ["xz", "-d", "-c"]),
    "brotli": (["brotli", "-q", "11", "-w", "24", "-c"], ["brotli", "-d", "-c"]),
}


def ensure_generated() -> None:
    p = DATASETS["random1m"]
    if not p.exists():
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(random.Random(20261122).randbytes(1_000_000))
    a = DATASETS["artificial"]
    if not a.exists():
        parts = [b"", b"a", b"A", b"aaaaaaaaaaaaaaaa" * 64, b"ABABABAB" * 128, bytes(range(256)) * 16,
                 b"The cat sat on the mat. " * 200, b"NASA, USA, GPU, HTML. " * 100, b", , , ,,, . . .. " * 100,
                 b"0123456789" * 500]
        a.write_bytes(b"\n".join(parts))


def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        while chunk := f.read(1 << 22):
            h.update(chunk)
    return h.hexdigest()


_sha_cache: dict[str, str] = {}


def dataset_sha(p: Path) -> str:
    key = f"{p}:{p.stat().st_size}:{p.stat().st_mtime_ns}"
    if key not in _sha_cache:
        _sha_cache[key] = sha256_file(p)
    return _sha_cache[key]


def peak_memory_of(proc: subprocess.Popen) -> int:
    """Peak working set of a finished child (Windows); 0 elsewhere (use /usr/bin/time there)."""
    if os.name != "nt":
        return 0

    class PMC(ctypes.Structure):
        _fields_ = [("cb", ctypes.c_ulong), ("PageFaultCount", ctypes.c_ulong),
                    ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                    ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                    ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t)]
    pmc = PMC()
    pmc.cb = ctypes.sizeof(PMC)
    psapi = ctypes.WinDLL("psapi")
    psapi.GetProcessMemoryInfo.argtypes = [ctypes.c_void_p, ctypes.POINTER(PMC), ctypes.c_ulong]
    ok = psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(proc._handle)), ctypes.byref(pmc), pmc.cb)
    return int(pmc.PeakWorkingSetSize) if ok else 0


def run(argv: list[str], stdin_path: Path | None = None, stdout_path: Path | None = None) -> tuple[float, int, bytes]:
    fin = open(stdin_path, "rb") if stdin_path else subprocess.DEVNULL
    fout = open(stdout_path, "wb") if stdout_path else subprocess.PIPE
    t0 = time.perf_counter()
    proc = subprocess.Popen(argv, stdin=fin, stdout=fout, stderr=subprocess.PIPE)
    out, err = proc.communicate()
    dt = time.perf_counter() - t0
    mem = peak_memory_of(proc)
    if stdin_path:
        fin.close()
    if stdout_path:
        fout.close()
    if proc.returncode != 0:
        raise RuntimeError(f"{argv} failed ({proc.returncode}): {err.decode(errors='replace')[:500]}")
    return dt, mem, out or b""


def tool_versions() -> dict:
    v = {}
    for name, argv in {"gzip": ["gzip", "--version"], "xz": ["xz", "--version"], "brotli": ["brotli", "--version"]}.items():
        try:
            v[name] = subprocess.run(argv, capture_output=True, text=True).stdout.splitlines()[0].strip()
        except Exception as e:  # pragma: no cover
            v[name] = f"unavailable: {e}"
    try:
        v["bzip2"] = subprocess.run(["bzip2", "--help"], capture_output=True, text=True).stderr.splitlines()[0].strip()
    except Exception as e:  # pragma: no cover
        v["bzip2"] = f"unavailable: {e}"
    return v


def git_commit() -> str:
    try:
        r = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, capture_output=True, text=True)
        dirty = subprocess.run(["git", "status", "--porcelain", "--untracked-files=no"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        return (r.stdout.strip() or "uncommitted") + ("+dirty" if dirty else "")
    except Exception:
        return "unknown"


def load_registry() -> list[dict]:
    if not REGISTRY.exists():
        return []
    return [json.loads(line) for line in REGISTRY.read_text(encoding="utf-8").splitlines() if line.strip()]


def run_internal(path: Path, tspec: str, codec: str) -> dict:
    t0 = time.perf_counter()
    proc = subprocess.Popen([str(HLAB), "bench", tspec, codec, str(path)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    out, err = proc.communicate()
    wall = time.perf_counter() - t0
    if proc.returncode != 0:
        raise RuntimeError(f"hlab bench failed: {err.decode(errors='replace')} {out.decode(errors='replace')}")
    rec = json.loads(out)
    rec["peak_memory_bytes"] = max(rec.get("peak_memory_bytes", 0), peak_memory_of(proc))
    rec["wall_seconds"] = round(wall, 3)
    rec["memory_note"] = "peak of one process doing transform+compress+decompress+inverse"
    return rec


def run_external(path: Path, tspec: str, tool: str) -> dict:
    TMP.mkdir(parents=True, exist_ok=True)
    stem = f"{os.getpid()}_{abs(hash((str(path), tspec, tool))) % 10**8}"
    t_in, t_c, t_d, t_back = (TMP / f"{stem}.{x}" for x in ("t", "c", "d", "back"))
    try:
        orig = path.stat().st_size
        tt0 = time.perf_counter()
        if tspec != "none":
            subprocess.run([str(HLAB), "encode", tspec, str(path), str(t_in)], check=True)
            src = t_in
        else:
            src = path
        t_transform = time.perf_counter() - tt0
        cargv, dargv = EXTERNAL[tool]
        ct, cmem, _ = run(cargv, src, t_c)
        dt, dmem, _ = run(dargv, t_c, t_d)
        ti0 = time.perf_counter()
        if tspec != "none":
            subprocess.run([str(HLAB), "decode", str(t_d), str(t_back)], check=True)
            final = t_back
        else:
            final = t_d
        t_inverse = time.perf_counter() - ti0
        ok = sha256_file(final) == dataset_sha(path)
        return {"original_bytes": orig, "transformed_bytes": src.stat().st_size, "compressed_bytes": t_c.stat().st_size,
                "t_transform_s": round(t_transform, 4), "t_compress_s": round(ct, 4), "t_decompress_s": round(dt, 4),
                "t_inverse_s": round(t_inverse, 4), "roundtrip_verified": ok,
                "peak_memory_bytes": max(cmem, dmem), "peak_memory_compress": cmem, "peak_memory_decompress": dmem,
                "memory_note": "external tool only (excludes hlab transform)"}
    finally:
        for p in (t_in, t_c, t_d, t_back):
            p.unlink(missing_ok=True)


def run_experiment(cfg_path: Path, force: bool = False, jobs: int = 1) -> list[dict]:
    cfg = json.loads(cfg_path.read_text(encoding="utf-8"))
    ensure_generated()
    if not HLAB.exists():
        sys.exit(f"missing {HLAB}; build first (cmake --build build)")
    hlab_hash = sha256_file(HLAB)[:12]
    versions = tool_versions()
    commit = git_commit()
    existing = load_registry()
    done = {(r["experiment_id"], r["dataset"], r["transform"], r["codec"], r.get("hlab_binary")) for r in existing}
    REGISTRY.parent.mkdir(parents=True, exist_ok=True)
    new = []
    exp_id = cfg["experiment_id"]
    lock = threading.Lock()
    tasks = []
    for ds in cfg["datasets"]:
        path = DATASETS[ds]
        if not path.exists():
            print(f"  [skip] dataset {ds} missing ({path})")
            continue
        dataset_sha(path)  # warm the cache before threads start
        for tspec in cfg["transforms"]:
            for codec in cfg["codecs"]:
                if (exp_id, ds, tspec, codec, hlab_hash) in done and not force:
                    continue
                tasks.append((ds, path, tspec, codec))

    def one(task):
        ds, path, tspec, codec = task
        base_codec = codec.split(":")[0]
        if base_codec in EXTERNAL:
            rec = run_external(path, tspec, base_codec)
            codec_version = versions.get(base_codec, "")
        else:
            rec = run_internal(path, tspec, codec)
            codec_version = rec.get("tool", "")
        orig = rec["original_bytes"]
        comp = rec["compressed_bytes"]
        full = {"experiment_id": exp_id, "name": cfg.get("name", ""), "timestamp": time.strftime("%Y-%m-%dT%H:%M:%S"),
                "git_commit": commit, "hlab_binary": hlab_hash, "dataset": ds, "dataset_sha256": dataset_sha(path),
                "transform": tspec, "codec": codec, "codec_version": codec_version,
                "original_bytes": orig, "transformed_bytes": rec["transformed_bytes"], "compressed_bytes": comp,
                "compression_ratio": round(orig / comp, 4) if comp else None,
                "bits_per_byte": round(8 * comp / orig, 4) if orig else None,
                "compression_time_seconds": round(rec["t_transform_s"] + rec["t_compress_s"], 4),
                "decompression_time_seconds": round(rec["t_decompress_s"] + rec["t_inverse_s"], 4),
                "peak_memory_bytes": rec["peak_memory_bytes"], "memory_note": rec.get("memory_note", ""),
                "parallel_jobs": jobs, "roundtrip_verified": bool(rec["roundtrip_verified"])}
        with lock:
            if not full["roundtrip_verified"]:
                print(f"  !!! ROUND TRIP FAILED: {ds} {tspec} {codec}")
            with open(REGISTRY, "a", encoding="utf-8", newline="\n") as f:
                f.write(json.dumps(full) + "\n")
            new.append(full)
            print(f"  {ds:10} {tspec:42} {codec:9} {comp:>11,}  {full['bits_per_byte']:.4f} bpb  "
                  f"c={full['compression_time_seconds']:.2f}s d={full['decompression_time_seconds']:.2f}s "
                  f"{'OK' if full['roundtrip_verified'] else 'FAIL'}", flush=True)

    # Longest tasks first (CM on big files) to balance the pool.
    tasks.sort(key=lambda t: -(t[1].stat().st_size * (40 if t[3].startswith("cm") else 1)))
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        list(pool.map(one, tasks))
    return new


if __name__ == "__main__":
    jobs = 1
    if "--jobs" in sys.argv:
        jobs = int(sys.argv[sys.argv.index("--jobs") + 1])
    args = [a for a in sys.argv[1:] if not a.startswith("--") and a != str(jobs)]
    if not args:
        sys.exit(__doc__)
    for a in args:
        print(f"== {a}")
        run_experiment(Path(a), force="--force" in sys.argv, jobs=jobs)
