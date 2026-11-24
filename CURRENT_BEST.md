# Current best configurations

Never overwritten silently: superseded entries move to the history table with their date.
All sizes are exact and round-trip verified (SHA-256 / byte comparison).

## Hutter target (re-check before any submission)
* Official record: **100,424,672** bytes (fx2-cmix-T, 24 Jul 2026). Threshold: **≤ 99,420,425**.
* Pending: cmix-neif 2.0 at 93,388,956 (would move the threshold to ≈ 92,455,066).
* **This project has no Hutter candidate yet.** Best measured enwik8 result below (EXP-0006):
  19,135,536 bytes for enwik8 — not comparable to enwik9 scores, and far from record-class
  models (which reach roughly 0.8 bpb on enwik9 vs our 1.53 bpb on enwik8).

## Best on enwik9 (1,000,000,000 bytes) — Large Text Compression Benchmark entry

| pipeline | codec | enwik9 bytes | decompressor (zipped source) | LTCB total | evidence |
|---|---|---:|---:|---:|---|
| `case:word+space:nl:8+dict:alpha:12000` | `cm:26:31` | **159,622,569** | 38,692 | **159,661,261** | results/ltcb/enwik9-hlab-0.2.1.json |

hlab 0.2.1 (2026-11-24): portable archives (exp and log from IEEE basic operations; Windows and
Linux builds make identical archives), 11 bytes more than 0.2. Compression 3,261 s, decompression
3,259 s (single thread, Ryzen 5 2600X), peak 4,544 / 4,773 MiB; SHA-256 verified. hlab 0.2
(2026-11-22): 159,622,558 bytes, 37,803-byte zip, LTCB total 159,660,361, 3,835 s / 3,609 s; its
archives decode only with the same C library. Estimated LTCB position ≈ #90 of ~245, between
zcm 0.93 (159,363,208) and slim 23d (159,842,292). For scale: our Hutter-format score (compressor +
decompressor + archive + options, estimate) is 159,700,010 — 59.0% larger than the Hutter record
100,424,672 (see REPORT.md §11.1).

## Best on enwik8 (100,000,000 bytes)

| rank | pipeline | codec | bytes | bpb | evidence |
|---|---|---|---:|---:|---|
| 1 | `case:word+space:nl:8+dict:alpha:12000` | `cm:26:31` | **19,135,536** | 1.531 | LTCB run, hlab 0.2.1 (results/ltcb/enwik8-hlab-0.2.1.json; 0.2: 19,135,536) |
| 2 | `case:word+space:nl:8+dict:alpha:12000` | `cm:25:31` | 19,289,696 | 1.543 | tuning (compress only) |
| 3 | `case:word+space:nl:8+dict:alpha:12000` | `cm:24:31` | 19,486,044 | 1.559 | tuning (compress only) |
| 4 | `case:word+space:nl:8+dict:alpha:12000` | `cm:24:15` | 19,981,964 | 1.599 | EXP-0006 |
| 5 | none | `cm:24:15` | 20,593,821 | 1.648 | EXP-0006 |
| — | `case:word+space:nl:8+dict:alpha:12000` | xz -9e | 23,524,208 | 1.882 | EXP-0006 |
| — | none | xz -9e (reference) | 24,831,648 | 1.987 | EXP-0006 |
| — | lpaq1 option 9 (published, LTCB; not run locally) | — | 19,755,948 | 1.580 | mattmahoney.net/dc/text.html |

Reproduce rank 1 (≈ 7 min each way, ≈ 3.2 GB RAM):
```sh
./build/hlab pack "case:word+space:nl:8+dict:alpha:12000" cm:26:31 benchmarks/datasets/enwik8/enwik8 enwik8.hl
./build/hlab unpack enwik8.hl enwik8.out
```

## Best on enwik7 (10,000,000 bytes) — decision dataset

| rank | pipeline | codec | bytes | bpb | evidence |
|---|---|---|---:|---:|---|
| 1 | `case:word+space:nl:8+dict:alpha:2048` | `cm:22:15` | **2,169,601** | 1.736 | EXP-0007 |
| 2 | `case:word+space:nl:8+dict:alpha:4096` | `cm:22:14` | 2,170,251 | 1.736 | EXP-0003 |
| 3 | `case:word+dict:alpha:4096` | `cm:22:14` | 2,175,173 | 1.740 | EXP-0003 |
| 4 | none | `cm:22:15` | 2,200,647 | 1.761 | EXP-0004 |
| — | none | xz -9e (reference) | 2,720,256 | 2.176 | EXP-0001 |

Not yet measured on enwik7: HIST feature (flags 16/31; −0.82% on top of flags 15 on enwik6).

Reproduce rank 1:
```sh
cmake -S . -B build -G Ninja && cmake --build build
./build/hlab bench "case:word+space:nl:8+dict:alpha:2048" cm:22:15 benchmarks/datasets/derived/enwik7
```

## Best on enwik6 (development set)
| pipeline | codec | bytes |
|---|---|---:|
| none | `cm:22:31` (all features incl. HIST) | **229,351** |
| none | `cm:22:15` | 231,248 |

## History
| date | dataset | best | bytes | note |
|---|---|---|---:|---|
| 2026-11-22 | enwik7 | none + cm:22 (hcm v1) | 2,291,752 | EXP-0001 |
| 2026-11-22 | enwik7 | none + cm:22:15 | 2,200,647 | EXP-0004 |
| 2026-11-22 | enwik7 | case:word+space:nl:8+dict:alpha:4096 + cm:22:14 | 2,170,251 | EXP-0003 |
| 2026-11-22 | enwik7 | case:word+space:nl:8+dict:alpha:2048 + cm:22:15 | 2,169,601 | EXP-0007 (current) |
| 2026-11-22 | enwik8 | none + cm:24:15 | 20,593,821 | EXP-0006 |
| 2026-11-22 | enwik8 | case:word+space:nl:8+dict:alpha:12000 + cm:24:15 | 19,981,964 | EXP-0006 |
| 2026-11-22 | enwik8 | case:word+space:nl:8+dict:alpha:12000 + cm:26:31 | 19,135,536 | LTCB run, hlab 0.2 |
| 2026-11-22 | enwik9 | case:word+space:nl:8+dict:alpha:12000 + cm:26:31 | 159,622,558 | LTCB run, hlab 0.2 (first enwik9 result) |
| 2026-11-24 | enwik8 | case:word+space:nl:8+dict:alpha:12000 + cm:26:31 | 19,135,536 | LTCB run, hlab 0.2.1 (current; portable archives) |
| 2026-11-24 | enwik9 | case:word+space:nl:8+dict:alpha:12000 + cm:26:31 | 159,622,569 | LTCB run, hlab 0.2.1 (current; portable archives) |
