# Current best configurations

Never overwritten silently: superseded entries move to the history table with their date.
All sizes are exact and round-trip verified (SHA-256 / byte comparison).

## Hutter target (re-check before any submission)
* Official record: **100,424,672** bytes (fx2-cmix-T, 24 Jul 2026). Threshold: **≤ 99,420,425**.
* Pending: cmix-neif 2.0 at 93,388,956 (would move the threshold to ≈ 92,455,066).
* **This project has no Hutter candidate yet.** Best measured enwik8 result below (EXP-0006):
  19,981,964 bytes for enwik8 — not comparable to enwik9 scores, and far from record-class
  models (which reach roughly 0.8 bpb on enwik9 vs our 1.60 bpb on enwik8).

## Best on enwik8 (100,000,000 bytes)

| rank | pipeline | codec | bytes | bpb | evidence |
|---|---|---|---:|---:|---|
| 1 | `case:word+space:nl:8+dict:alpha:12000` | `cm:24:15` | **19,981,964** | 1.599 | EXP-0006 |
| 2 | `case:word+space:nl:8+dict:alpha:4096` | `cm:24:15` | 20,069,664 | 1.606 | EXP-0006 |
| 3 | none | `cm:24:15` | 20,593,821 | 1.648 | EXP-0006 |
| — | `case:word+space:nl:8+dict:alpha:12000` | xz -9e | 23,524,208 | 1.882 | EXP-0006 |
| — | none | xz -9e (reference) | 24,831,648 | 1.987 | EXP-0006 |
| — | lpaq1 option 9 (published, LTCB; not run locally) | — | 19,755,948 | 1.580 | mattmahoney.net/dc/text.html |

Reproduce rank 1 (≈ 12 min, ≈ 1.1 GB RAM):
```sh
./build/hlab bench "case:word+space:nl:8+dict:alpha:12000" cm:24:15 benchmarks/datasets/enwik8/enwik8
```
Not yet measured on enwik8: HIST (flag 16).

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
| 2026-11-22 | enwik8 | case:word+space:nl:8+dict:alpha:12000 + cm:24:15 | 19,981,964 | EXP-0006 (current) |
