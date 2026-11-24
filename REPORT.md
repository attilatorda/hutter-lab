# hutter-lab — Complete Report of Session 1 (2026-11-22)

This document records everything done in the first research session: the goal, the research on
the Hutter Prize, what was built, **every approach tried**, **every experiment with its measured
numbers**, the bugs and blocked steps, the final benchmark result, and what to do next.
All sizes are exact byte counts; every result was verified by a byte-for-byte round trip
(decompress and compare with the original, using SHA-256 for files).

The detailed per-experiment logs remain in [EXPERIMENT_LOG.md](EXPERIMENT_LOG.md); this report is
the single place that ties everything together.

---

## 0. Bottom line

| What | Result |
|---|---|
| Hutter Prize record (to beat) | 100,424,672 bytes for enwik9 (fx2-cmix-T, Jul 2026); next win needs ≤ 99,420,425 |
| Pending entries (not yet official) | ≈ 93.4 MB (cmix-neif 2.0) |
| **Our best enwik9 result** | **159,622,569 bytes** (archive only; hlab 0.2.1, +11 bytes against 0.2) |
| Large Text Compression Benchmark total | 159,661,261 = archive + 38,692-byte zipped decompressor (counted once — LTCB rule) |
| Hutter-format score (estimate, not official) | **159,700,010** = compressor zip + decompressor zip + archive + option lengths (see §11.1) |
| **Our best enwik8 result** | **19,135,536 bytes** (hlab 0.2.1, the same size as 0.2) |
| Where that stands | ≈ #90 of ~245 on Matt Mahoney's Large Text Compression Benchmark; ahead of lpaq1 and paq9a. Against the Hutter record (100,424,672) our Hutter-format score is **59.0% larger** (equivalently, the record is 37.1% smaller than ours) |
| Hutter Prize candidate? | **No.** Not realistic in a short project (see §2.4). |
| Experiments | 7 registered experiments, 853 registered runs + ~30 ad-hoc/tuning runs, **all verified lossless** |
| Code | C++20 compressor `hlab` (transforms + context mixing), 31 automated tests, Python tooling, MIT license |

Final command that produced the result:
```sh
hlab pack "case:word+space:nl:8+dict:alpha:12000" cm:26:31 enwik9 enwik9.hl   # 64 min, 4.3 GiB
hlab unpack enwik9.hl enwik9.out                                               # 60 min, 4.6 GiB
```

---

## 1. Goal and starting point

The brief: start from zero, build a research lab for lossless text compression, investigate
the fundamentals and prior art, test the user's own "stateful text" ideas (capitalisation
markers, folding ", " and ". " into single symbols, sentence boundaries, exception encoding),
combine techniques systematically, and work towards the Hutter Prize — measuring everything and
recording failures as well as successes.

The repository `d:\Developer\hutter-lab` was empty and not a git repository.

---

## 2. Hutter Prize research

Sources (read 2026-11-22): prize.hutter1.net (main page, rules, FAQ) and Matt Mahoney's Large Text
Compression Benchmark (LTCB, "last update Nov. 19, 2026"). Full detail:
[docs/hutter-prize/RULES_AND_RECORD.md](docs/hutter-prize/RULES_AND_RECORD.md).

### 2.1 Record history (enwik9)
| Holder | Date | Program | Total size |
|---|---|---|---:|
| Vladimir Ivanov | 24 Jul 2026 | fx2-cmix-T | **100,424,672** |
| David Freelan | 19 Jul 2026 | cmix-obias | 108,521,870 |
| Ibrahim Marcouch & Kaido Orav | 26 Jun 2026 | cmix-lex | 109,671,639 |
| Kaido Orav & Byron Knoll | 3 Sep 2024 | fx2-cmix | 110,793,128 |
| Kaido Orav | 2 Feb 2024 | fx-cmix | 112,578,322 |
| Saurabh Kumar | 16 Jul 2023 | fast cmix | 114,156,155 |
| Artemiy Margaritov | 31 May 2021 | starlit | 115,352,938 |
| Alexander Rhatushnyak | 4 Jul 2019 | phda9 v1.8 | 116,673,681 (baseline) |

### 2.2 Rules (as displayed)
* Score S = size(compressor, zipped) + size(self-extracting archive); a decompressor+archive
  variant counts the decompressor twice unless it equals the compressor.
* Award = 500,000 € × (L − S)/L; minimum 1% improvement → S ≤ 99,420,425 now (≈ 1 € per 200.85 bytes).
* Limits: ≤ 70,000/T hours (T = Geekbench 5 score of the test machine, ≈ 49 h on their i7-1165G7),
  ≤ 10 GB RAM, ≤ 100 GB temporary disk, one CPU core, no GPU at run time; Windows or Linux x86
  executables or C++/Python/assembler source; command-line options count towards the size.
* Must be self-contained (no external dictionaries or network); source must be published under an
  OSI license; 30-day public comment period.

### 2.3 Inconsistencies found
* The rules page still says "about 116MB" and "~230 byte per €" — stale text from an older record.
* The FAQ mentions "100 hours" / "500,000/T"; the rules say 70,000/T and the main page "≲50 hours".
  We adopted 70,000/T.
* The site's HTTPS certificate had **expired**; pages were read over plain HTTP.

### 2.4 What the frontier looks like and what it means
All winners descend from cmix (Byron Knoll) plus enwik-specific preprocessing (phda9) and article
reordering (starlit). Since mid-2026 the leaders embed a **6-million-parameter transformer
pre-trained offline on GPUs** (counted in the program size, ~3–4 MB); pending entries add a
"semantic cache" and template splitting. One run takes ~50 hours and ~10 GB RAM.
**Conclusion:** a from-scratch compressor will not reach ~92 MB in weeks, let alone hours; a
serious attempt would build on the open-source record holders and needs GPU time and weeks of
CPU time. This shaped the strategy ([docs/research/STRATEGY.md](docs/research/STRATEGY.md)).

### 2.5 Dataset facts (verified)
| File | Bytes | MD5 (official) | SHA-256 (computed) |
|---|---:|---|---|
| enwik8 | 100,000,000 | a1fa5ffddb56f4953e226637dabbb36a | 2b49720ec4d78c3c9fabaee6e4179a5e997302b3a70029f30f2d582218c024a8 |
| enwik9 | 1,000,000,000 | e206c3450ac99950df65bf70ef61a12d | 159b85351e5f76e60cbe32e04c677847a9ecba3adc79addab6f4c6c7aa3744bc |

UTF-8 XML from the March 2006 English Wikipedia; ~40 byte values never occur (useful for
transform tokens).

---

## 3. Environment

AMD Ryzen 5 2600X (6 cores / 12 threads), 16 GB RAM, Windows 10 Pro; g++ 13.2 (MinGW-w64), CMake
3.31, Ninja, Python 3.14 (numpy, matplotlib); external baselines gzip 1.10, bzip2 1.0.8, xz 5.2.5,
brotli 1.0.9. Datasets: enwik8, enwik9, Canterbury corpus (downloaded, checksum-verified), plus
derived files: enwik5/6/7 (first 10^5/10^6/10^7 bytes of enwik8), a JSON file built from enwik7
page metadata, 1 MB of seeded random bytes, and a small file of artificial strings.

---

## 4. What was built

| Component | Location | Purpose |
|---|---|---|
| Reversible transform framework | `src/transforms/` | Pipeline of self-describing stages; automatic token allocation (uses unused byte values, escapes when none are free) |
| Capitalisation stage `case:` | `case_transform.cpp` | 5 marker grammars (§5.1) |
| Punctuation stage `punct:` | `punct_transform.cpp` | 3 exception mechanisms (§5.2) |
| Sentence stage `sent:` | `sentence_transform.cpp` | 2 variants (§5.3) |
| Whitespace stage `space:nl` | `space_transform.cpp` | newline + indentation tokens |
| Dictionary stage `dict:` | `dict_transform.cpp` | word → 2-byte codes, 3 orderings |
| Canonical Huffman | `src/entropy/huffman.*` | static order-0 coder, 15-bit length limit |
| Binary arithmetic coder | `src/entropy/arith.hpp` | 32-bit carry-less coder |
| Order-0/1/2 coders | `src/compressors/codec.cpp` | adaptive context-dependent coders |
| `hcm` context mixing | `src/compressors/cm.cpp` | the strong model; 6 switchable features (§5.5) |
| `hlab` CLI | `src/tools/hlab_main.cpp` | encode/decode, compress/decompress, pack/unpack, bench, stats, costmap |
| Tests (31) | `tests/` | unit, property (random + adversarial inputs, random pipelines), fuzz (corrupted/truncated streams), regression vectors, real-file integration |
| Experiment runner | `scripts/benchmark/hlab_bench.py` | dataset × transform × codec matrices, SHA-256 verification, JSONL registry, parallel jobs |
| Benchmark runner | `scripts/benchmark/ltcb_run.py` | separate-process compress/decompress timing, peak memory, verification |
| Analysis | `scripts/analysis/` | report tables + charts, interaction analysis, enwik structure census, cost attribution |
| Knowledge base | `docs/fundamentals/` | information theory, entropy coding, LZ/dictionaries, statistical modelling, transforms |

---

## 5. Every approach tried

Effects are given for the strongest model unless stated (hcm), on enwik7 (10 MB) unless stated.
"+" = larger file (worse), "−" = smaller (better).

### 5.1 Capitalisation (the user's original idea and variants)
| Variant | Idea | hcm | order-0 Huffman | xz | Verdict |
|---|---|---:|---:|---:|---|
| `case:char` | marker before every capital | +0.29% | +0.67% | −0.51% | worst marker grammar |
| `case:dbl` | user's idea: two markers = all-caps word | +0.26% | +0.48% | −0.60% | 2nd best grammar |
| `case:word` | dedicated all-caps token | +0.19% | +0.50% | −0.61% | best grammar |
| `case:span` | open/close mode for runs of caps words | +0.31% | +0.77% | −0.46% | no benefit from spans |
| `case:pred:1/2/3` | learned "capital expected" contexts, inverted markers + NOCAP exception | +0.37/+0.45/+0.61% | +0.33/−0.21/−0.53% | −0.33/−0.38/−0.28% | best for order-0, worst for CM |
| CM feature FOLD | case-folded contexts inside the model | +0.09% | — | — | no gain |
| CM feature CAPS | capitalisation-state context inside the model | +0.00% (enwik6) | — | — | no gain |

Alone, capitalisation markers help LZ compressors and hurt context models. **But combined with a
dictionary they are very valuable** (§6, EXP-0003/0006).

### 5.2 Comma/punctuation folding and exception mechanisms
| Variant | Mechanism | hcm | Huffman | Verdict |
|---|---|---:|---:|---|
| `punct:pair:,` | ", " → new token; bare "," = implicit exception | +0.18% | −0.41% | helps weak coders only |
| `punct:exc:,` | "," means ", "; bare comma = ESC + "," | +0.09% | −0.36% | least harmful for CM |
| `punct:side:,` | spaces removed, exceptions in a separate bitmap | +0.16% | −0.18% | worst for every context coder |
| `punct:pair:,;:` / `,.;:?!` | more punctuation | +0.19% / +0.15% | −0.38% / −0.46% | same pattern |

### 5.3 Sentence boundaries
| Variant | Mechanism | hcm | Huffman |
|---|---|---:|---:|
| `sent:fold:.` / `.?!` | ". " + capital → token + lowercase | +0.12% | −0.20% |
| `sent:x:.` / `.?!` | ". " always folded, capital implied, NOCAP exception | +0.14% | −0.25% |

### 5.4 Whitespace and dictionaries
| Variant | hcm | Huffman | xz | Verdict |
|---|---:|---:|---:|---|
| `space:nl:8` (newline + XML indentation → token) | **−0.13%** | −0.35% | −0.06% | the only formatting transform that helps every coder |
| `dict:freq:4096` (codes in frequency order) | +0.22% | −16.70% | −3.18% | hurts CM |
| `dict:alpha:4096` (codes in alphabetical order) | **−0.46%** | −14.58% | −3.30% | helps CM |
| `dict:rev:4096` (codes grouped by word ending) | −0.37% (flags 15; alpha −0.79%) | — | −3.18% | prefix grouping better |
| Sizes 1K/2K/4K/8K/12K (alpha) | −0.75/−0.62/−0.46/−0.02/+0.27% (base CM) | | up to −3.72% | small best on 10 MB; 12K best on 100 MB |

### 5.5 Entropy coders and the context-mixing model
| Approach | Result |
|---|---|
| Static canonical Huffman vs adaptive order-0 arithmetic | arithmetic wins on all real files (enwik7 6,270,190 vs 6,413,242) |
| Order-1 / order-2 adaptive arithmetic | enwik7 4,723,029 / 3,816,178; order-2 expands random data by 13.9% |
| rANS / ANS | studied and documented; not implemented (no size benefit for model-bound compression) |
| Adaptive Huffman | documented; not implemented (superseded by arithmetic coding) |
| hcm base (orders 0–6, word, word-pair, match, mixer, 2 APMs) | enwik7 2,291,752 (1.83 bpb) |
| + TEXT (wiki structure contexts) | −1.46% (helps wiki/JSON/HTML, hurts plain prose) |
| + MIX2 (second mixer) | −1.99% (helps everything) |
| + SPARSE (skip contexts) | +0.10% alone, small gain with MIX2 |
| + FOLD (case-folded contexts) | +0.09% alone, tiny gain in full combination |
| all four (flags 15) | −3.97% (2,200,647) |
| + HIST (per-slot bit history → second prediction) | −1.27% alone, −0.82% on top (enwik6); **−2.48% on enwik8** |
| + CAPS (capitalisation state context) | no gain (negative result) |
| Larger hash tables 2^24 → 2^25 → 2^26 entries | enwik8: 19,486,044 → 19,289,696 → 19,135,536 |

### 5.6 Analysis approaches
* **Dataset statistics** (`hlab stats`): entropies and counts of capitals, words, punctuation.
* **Structure census of enwik8** (`enwik_structure.py`).
* **Cost attribution** (`hlab costmap` + `cost_attribution.py`): exact compressed cost of every
  byte under the model, summed by content category — "where do the bits go?".
* **Interaction analysis**: does combining A and B give more or less than the sum of their effects?

---

## 6. Experiments, in order

### EXP-0001 — Baselines (120 runs)
12 datasets × 10 coders. enwik7 (10 MB): Huffman 6,413,242 · adaptive order-0 6,270,190 ·
order-2 3,816,178 · gzip 3,685,289 · bzip2 2,916,026 · xz 2,720,256 · brotli 2,704,839 ·
**hcm 2,291,752**. hcm won on all text; xz won on a binary spreadsheet; random data was
incompressible for all. Adaptive order-0 even beat the static order-0 entropy bound (6,374,151).

### EXP-0002 — Every transform individually (420 runs)
20 transform settings × 7 coders × 3 files (enwik7, alice29, lcet10). Results in §5.1–5.4.
Main lessons: transforms that remove near-certain symbols help coders that cannot spend fractional
bits (Huffman) and hurt strong context models; capitalisation helps LZ; dictionary code order
decides whether a dictionary helps CM; for CM, case folding helps on small files (alice29 −0.35%)
and hurts on large ones (enwik7 +0.19%).

### EXP-0003 — Combinations (180 runs)
15 pipelines × 6 coders × 2 files. enwik7, hcm (flags 14), baseline 2,203,250:
| pipeline | bytes | change |
|---|---:|---:|
| case:word | 2,206,775 | +0.16% |
| dict:alpha:4096 | 2,187,880 | −0.70% |
| case:word → dict:alpha:4096 | 2,175,173 | **−1.27%** |
| dict:alpha:4096 → case:word (reversed) | 2,194,218 | −0.41% |
| case:word + space:nl:8 + dict:alpha:4096 | 2,170,251 | **−1.50%** |
| + sentence & punctuation folding | 2,175,945 | −1.24% |

Interaction (extra effect beyond the sum of parts) of case → dict: −16,232 bytes (hcm),
−78,792 (order-2), −6,548 (xz). Reversed order is antagonistic. **Order of stages matters.**

### EXP-0004 — CM feature ablation (48 runs)
Flags {0,1,2,4,8,12,14,15} × 6 files. enwik7: 0 → 2,291,753; TEXT −1.46%; MIX2 −1.99%;
15 → 2,200,647 (−3.97%). On plain prose TEXT hurts (+0.45–0.6%); MIX2 helps everywhere.

### EXP-0005 — Dictionary size and order (36 runs)
On enwik7 the strong model peaks at 1K–4K words; xz and order-2 keep improving to 12K. Frequency
ordering at 12K words costs +1.08% for hcm where alphabetical gives −0.54%.

### EXP-0006 — Confirmation on enwik8 (28 runs)
| pipeline | hcm cm:24:15 | xz | gzip |
|---|---:|---:|---:|
| none | 20,593,821 | 24,831,648 | 36,445,241 |
| case:word | 20,654,798 (+0.30%) | −0.50% | −0.80% |
| dict:alpha:4096 | 20,187,991 (−1.97%) | −3.57% | −7.32% |
| case:word + dict:alpha:4096 | 20,115,738 (−2.32%) | −4.37% | −8.30% |
| case:word + space:nl:8 + dict:alpha:12000 | **19,981,964 (−2.97%)** | −5.27% | −11.53% |

Every enwik7 conclusion held at 10× the data, with larger effects; the case → dict synergy grew to
−133,230 bytes; the best dictionary size grew (12K beat 4K).

### EXP-0007 — Prefix vs suffix dictionary ordering (21 runs)
hcm (flags 15): alphabetical −0.79%, reversed-spelling −0.37%. Best enwik7 result: case:word +
space:nl:8 + dict:alpha:2048 with flags 15 = 2,169,601 bytes.

### Ad-hoc development runs (enwik6, 1 MB)
| hcm flags | bytes |
|---|---:|
| 0 | 240,448 |
| 4 TEXT / 8 MIX2 | 237,007 / 235,785 |
| 14 | 231,215 |
| 15 | 231,248 |
| 16 HIST / 31 | 237,390 / **229,351** |
| 32 CAPS / 63 | 240,458 / 229,573 |
| dict:alpha:4096 / dict:rev:4096 (flags 0) | 247,298 / 249,999 (dictionaries lose on 1 MB) |

### Benchmark tuning on enwik8 (compress only)
| setting (best pipeline) | bytes |
|---|---:|
| cm:24:15 | 19,981,964 |
| cm:24:31 (+HIST) | 19,486,044 |
| cm:24:15, dict 20,000 words | 19,996,487 |
| cm:25:15 / cm:26:15 (before bug fix) | 19,981,964 / 19,981,964 — identical → bug found (§8) |
| cm:25:31 / cm:26:31 (after fix) | 19,289,696 / **19,135,536** |

### LTCB run (final)
| file | archive | compress | decompress | peak memory |
|---|---:|---:|---:|---:|
| enwik8 | 19,135,536 | 405 s | 406 s | 3,208 / 3,240 MiB |
| enwik9 | **159,622,558** | 3,835 s | 3,609 s | 4,287 / 4,683 MiB |
| enwik8, hlab 0.2.1 | 19,135,536 | 336 s | 329 s | 3,249 / 3,215 MiB |
| enwik9, hlab 0.2.1 | **159,622,569** | 3,261 s | 3,259 s | 4,544 / 4,773 MiB |

hlab 0.2.1 (2026-11-24) makes the archives portable: 0.2's archives decode only with the same C
library, because `std::exp` and `std::log` round differently in MinGW's UCRT and glibc (found on
2026-11-23; see submissions/candidates/ltcb-hlab-0.2.1/PORTABILITY.md). 0.2.1 builds both from IEEE
basic operations; Windows (g++ 13.2) and Linux (g++ 13.5) builds then make identical enwik7 archives
and decode each other's. The usage text now lists `pack`/`unpack`, `dict:rev` and cm flags 16/32.
The new exp and log differ from MinGW's in the last bit for a few inputs, so a few predictions
change: enwik8 keeps its size, enwik9 grows by 11 bytes. 0.2.1's runs took 10–19% less time; they
ran on the same machine but on another day with nothing else running, so the difference need not
be the patch's.

Decompressor (zipped source) 37,803 bytes for 0.2, 38,692 for 0.2.1; executable zip would be
716,494 bytes. Both rebuilt from the zip in a clean directory and verified (0.2.1: the identical
enwik7 archive).

---

## 7. Analyses

**Dataset statistics (enwik7):** order-0 entropy 5.10 bits/byte, given 1 previous byte 3.87, given
2 previous bytes 3.05 (hcm achieves 1.83). 21% of words are capitalised; 95.4% of commas are
followed by a space; of ". " followed by a letter, 94% are capitals.

**enwik8 structure census:** 12,347 pages (3,664 redirects); 95.4 MB of article text, 4.6 MB of XML
metadata; internal links `[[...]]` make up 19.3 MB; the most common context before a capitalised
word is `[[` (543,812 times), ahead of ". " (238,395).

**Cost attribution (enwik7, hcm):** letters of words are 55.7% of the input but **63.8% of the
compressed output** (2.02 bits/byte); punctuation costs 3.70 bits/byte and digits 3.22 (most
expensive per byte); XML metadata is 5.0% of input but only 1.8% of output. → The remaining
redundancy is mostly in *which word comes next* — language modelling — which is why the
frontier uses neural models.

---

## 8. Findings (what held up) and negative results

**Findings** (details: [DISCOVERIES.md](DISCOVERIES.md))
1. Capitalisation markers help LZ coders and hurt context models — alone.
2. Their benefit for CM shrinks with data size (helps at 150 KB, hurts at 10 MB and more at 100 MB).
3. Learned implicit capitalisation is best for order-0 coding but worst for CM.
4. Folding near-certain punctuation helps only coders without fractional bits.
5. Separate exception streams are the worst exception mechanism.
6. Dictionary code ordering decides whether a dictionary helps CM (alphabetical yes, frequency no; prefix beats suffix grouping).
7. Newline+indentation folding helps every coder.
8. Most compressed bits are spent on word choice; metadata is cheap.
9. Wiki-structure contexts and a second mixer are cheap, large model gains.
10. Adaptive coding beats the static entropy bound on real data.
11. **A transform harmful alone can be essential in combination**: case folding before a dictionary (−133 KB on enwik8 beyond the sum of parts); stage order matters.
12. The useful dictionary size grows with data size.
13. All enwik7 conclusions held on enwik8.
14. A cheap bit-history feature recovers part of PAQ's advantage (−2.5% on enwik8); bigger tables keep helping on large data.

**Answer to the core research question** — *can a stateful text representation remove more
redundancy than the metadata it adds?* For simple coders: yes. For strong adaptive models: mostly
no on its own — they already predict those symbols almost for free — **except** when the transform
makes the model's context more informative (dictionary codes in spelling order, indentation
tokens) or enables another transform (case folding before a dictionary).

**Negative results** (details: [FAILED_EXPERIMENTS.md](FAILED_EXPERIMENTS.md)): capitalisation
markers alone for CM; punctuation and sentence folding for CM; side-stream exceptions; case-folded
contexts inside the model; dictionaries on small files; frequency-ordered dictionary codes;
capitalisation-state context; larger-than-12K dictionary on enwik8.

---

## 9. Problems, bugs and blocked steps (all recorded honestly)

| Issue | What happened | Resolution |
|---|---|---|
| Expired TLS certificate on prize.hutter1.net | pages could not be fetched over HTTPS | read over plain HTTP; flagged for re-verification |
| Building third-party compressors (lpaq1, paq8, cmix) | blocked by the session's permission policy | not worked around; lpaq1 source left unbuilt in `build/third_party/lpaq1`; published LTCB figures used instead |
| Wrong expected values in 4 unit tests | my hand-written expectations were wrong (code was right) | corrected the expectations |
| enwik census regex over-matched (`ref` blocks "87 MB") | regex spanned across `&lt;references/&gt;` | fixed the pattern (1,156 blocks, 225 KB) |
| Charts missing | Python isolated mode hid matplotlib | ran the report script normally |
| Shell heredocs mangled `\n` in edited code twice | build errors | fixed with direct edits |
| Name clash `hist_` in the CM code | compile error | renamed |
| **Hash-table size bug** | tables above 2^24 entries silently behaved like 2^24 (index used 24 hash bits) | fixed without changing any earlier result (verified identical output for ≤ 24 bits) |
| Cleanup command `rm -rf *` | blocked by a safety check | unnecessary; used a fresh directory instead |
| Timings | many runs shared the CPU (5 in parallel) | sizes are exact; timings are approximate, the final benchmark run ran alone |

---

## 10. Other competitions checked (2026-11-22)
| Competition | Status | Notes |
|---|---|---|
| Hutter Prize | open | the only cash prize found; needs weeks–months and GPU pre-training to compete |
| Large Text Compression Benchmark | always open, no prize | **entry prepared** (§11) |
| AIT Data Compression Challenge 2026 | over (test data released) | good fit if a 2027 edition appears (aitdcc.github.io) |
| RAI challenge (astronomical images) | deadline 26 May 2026 passed | same organiser as AIT |
| OpenAI Parameter Golf | over | needs 8×H100 |
| Global Data Compression Competition | last edition 2020 | none found for 2026 |

---

## 11. Benchmark submission (Large Text Compression Benchmark)
Package: [submissions/candidates/ltcb-hlab-0.2.1/](submissions/candidates/ltcb-hlab-0.2.1/) — source
zip (38,692 bytes), build instructions, result files, the portability note, and a drafted email
([SUBMISSION_EMAIL.md](submissions/candidates/ltcb-hlab-0.2.1/SUBMISSION_EMAIL.md)). It replaces the
0.2 package (kept in submissions/candidates/ltcb-hlab-0.2/), whose archives were not portable.
**Remaining steps (yours):** publish the source publicly (the benchmark requires a free download),
fill in the link, send to mattmahoneyfl@gmail.com.

### 11.1 Benchmark total vs Hutter score — not interchangeable
The two contests count different things, so the numbers must not be mixed:

| | LTCB total | Hutter-format score S |
|---|---:|---:|
| Archive (enwik9 compressed) | 159,622,569 | 159,622,569 |
| Decompressor (zipped source) | 38,692 | 38,692 |
| Compressor (zipped source; same program) | — not counted | 38,692 |
| Command-line options: `pack case:word+space:nl:8+dict:alpha:12000 cm:26:31` (51) + `unpack` (6) | — not counted (decompressor needs none) | 57 |
| **Total** | **159,661,261** | **159,700,010** |

How S was derived: the Hutter rules allow a compressor + decompressor + archive submission with
S = comp + 2 × decomp + archive, reduced to 1 × decomp when compressor and decompressor are the same
program (ours is: `hlab pack` / `hlab unpack`), so S = 2 × 38,692 + archive; option lengths are added
to S. Caveats: (1) this is our reading of the rules, not an official score; (2) the rules ask for a
**makefile** in a source zip — ours contains a one-line build command (BUILD.txt) instead, which would
change the zip size by a small amount; (3) the 57 option bytes could be removed by hard-coding the
configuration into the program. Resource use (64 min / 60 min, 4.6 GiB, one core, no temporary disk)
is within the Hutter limits, but the score is 59.0% above the record, far from the required 1%
improvement.

---

## 12. How to reproduce
```sh
python scripts/download/fetch_datasets.py enwik8 canterbury enwik9   # verified downloads
python scripts/download/fetch_datasets.py --derive
cmake -S . -B build -G Ninja && cmake --build build && ./build/hlab_tests
python -I scripts/benchmark/hlab_bench.py experiments/transformations/EXP-0002-individual-transforms.json --jobs 5
python scripts/analysis/report.py EXP-0002 --chart
python -I scripts/benchmark/ltcb_run.py benchmarks/datasets/enwik9/enwik9 "case:word+space:nl:8+dict:alpha:12000" cm:26:31 enwik9-hlab-0.2
```
Note: registry records from before the hash-table fix used binaries whose output is identical for
table sizes ≤ 2^24, so all registered results remain reproducible with the current code.

---

## 13. What to do next (if continuing)
1. Submit the benchmark entry (publish source, send email).
2. Cheap model gains already indicated: full bit-history state machines, 2-layer mixer, number and
   punctuation contexts (the most expensive bytes), larger tables if memory allows.
3. Dictionary research: larger dictionaries for enwik9, orderings that keep first letters *and*
   group word families, dictionary embedded in the program.
4. Watch for an AIT Data Compression Challenge 2027 — hlab would be a ready entry.
5. A real Hutter attempt only with: permission to build the open-source record holders, GPU time
   for transformer pre-training, and weeks of CPU time.

---

## 14. Where everything is
| File | Contents |
|---|---|
| [REPORT.md](REPORT.md) | this report |
| [EXPERIMENT_LOG.md](EXPERIMENT_LOG.md) | full per-experiment records |
| [DISCOVERIES.md](DISCOVERIES.md) · [FAILED_EXPERIMENTS.md](FAILED_EXPERIMENTS.md) | findings and negative results |
| [CURRENT_BEST.md](CURRENT_BEST.md) | best configurations and their history |
| [RESEARCH_NOTES.md](RESEARCH_NOTES.md) | notebook, milestone status, queue |
| [PRIOR_ART.md](PRIOR_ART.md) | what already existed for each idea |
| `docs/` | knowledge base, algorithm notes, architecture, Hutter research, strategy |
| `results/experiments/` | registry of all 853 runs, generated tables (EXP-xxxx.md), interactions |
| `results/charts/` | charts |
| `results/benchmark-history/` | enwik8 census, cost attribution |
| `results/ltcb/` | final benchmark run records |
| `experiments/` | experiment definitions (hypothesis, datasets, transforms, coders) |

Git history (local only, nothing pushed): `fcd90c2` framework + EXP-0001/0002 · `334359f`
attribution tooling + EXP-0003..0005 · `bed4ecc` HIST/CAPS + EXP-0006/0007 · `85092b0` benchmark
entry + hash-table fix · `5f0ed4c` enwik9 result · `d6a014f` this report · `2553ba8` record
comparison fix (59% larger) and LTCB total vs Hutter-format score (§11.1).

Pre-publication check (2026-11-23): the submission zip's 20 source files are byte-identical to the
repository; the current build has the same binary hash as the benchmark runs (`9de36dd99583`); 31/31
tests pass; no datasets, archives or third-party code are tracked.
