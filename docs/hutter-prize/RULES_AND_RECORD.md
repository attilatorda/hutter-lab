# Hutter Prize — rules, current record and target (snapshot 2026-11-22)

> **Retrieved:** 2026-11-22 from `http://prize.hutter1.net/` (main page), `http://prize.hutter1.net/hrules.htm`
> (detailed rules), `http://prize.hutter1.net/hfaq.htm` (FAQ), and Matt Mahoney's Large Text Compression
> Benchmark `https://mattmahoney.net/dc/text.html` (page states "Last update: Nov. 19, 2026") and
> `https://mattmahoney.net/dc/textdata.html`.
>
> Note: the HTTPS endpoint of `prize.hutter1.net` served an **expired TLS certificate** on 2026-11-22;
> the pages were read over plain HTTP. Content should be re-verified before any real submission.
>
> **Re-check all of this before any serious submission. The rules say they "may change at any time without notice".**

## 1. Current official record

| Field | Value |
|---|---|
| Holder | **Vladimir Ivanov** |
| Program | **fx2-cmix-T** (a.k.a. fx2-cmix-transformer) |
| Date | 24 Jul 2026 (awarded 30 Sep 2026 according to the LTCB page) |
| Total size S | **100,424,672 bytes** |
| Breakdown (LTCB) | archive9 96,996,198 + compressor 3,428,474 = 100,424,672 |
| Improvement | 7.46 %, award 37,300 € |
| Resources | ~10 GB RAM, ~50 h |

The main page's task statement reads: *"S:=S1+S2 < L := 100'424'672 (previous record)"*.

### 1.1 Award formula and threshold

From the rules page: **Award = Z × (L − S) / L**, Z = 500,000 €, L = previous record, minimum award 1 % of Z.

* 1 % threshold: S must satisfy (L − S)/L ≥ 0.01 → **S ≤ 99,420,425 bytes** (main page shows "<99'420'425").
* Bytes needed vs. current record: **≥ 1,004,247 bytes** saved.
* Value of one euro: L / Z = 100,424,672 / 500,000 ≈ **200.85 bytes per €**.
  (The rules page still says "~230 byte" and "~1MB" — stale text from an earlier L.)

### 1.2 History of enwik9 records (main page table)

| Author | Date | Program | Total size | % | Award |
|---|---|---|---:|---:|---:|
| Vladimir Ivanov | 24 Jul 2026 | fx2-cmix-T | 100,424,672 | 7.46 % | 37,300 € |
| David Freelan | 19 Jul 2026 | cmix-obias | 108,521,870 | 1.05 % | 5,240 € |
| Ibrahim Marcouch & Kaido Orav | 26 Jun 2026 | cmix-lex | 109,671,639 | 1.01 % | 5,050 € |
| Kaido Orav & Byron Knoll | 3 Sep 2024 | fx2-cmix | 110,793,128 | 1.59 % | 7,950 € |
| Kaido Orav | 2 Feb 2024 | fx-cmix | 112,578,322 | 1.38 % | 6,911 € |
| Saurabh Kumar | 16 Jul 2023 | fast cmix | 114,156,155 | 1.04 % | 5,187 € |
| Artemiy Margaritov | 31 May 2021 | starlit | 115,352,938 | 1.1 % | 9,000 € |
| Alexander Rhatushnyak | 4 Jul 2019 | phda9v1.8 | 116,673,681 | — | pre-prize baseline |

Total payout so far (main page): 85,485 €.

### 1.3 The moving target: pending / unofficial entries (LTCB, Nov 2026)

The official L will very likely drop soon. Entries listed on the LTCB page (not yet awarded unless stated):

| Program | Author | Date | archive9 | compressor | Total | Status (LTCB text) |
|---|---|---|---:|---:|---:|---|
| cmix-neif 2.0 | Marcus Wölk | 30 Oct 2026 | 89,346,392 | 4,042,564 | **93,388,956** | "valid Hutter prize submission" (pending) |
| cmix-neif 1.0 | Marcus Wölk | 5 Oct 2026 | 91,913,343 | 4,000,689+19 | 95,914,051 | pending |
| cmix-neif-beehive | V. Malinovskii | 23 Oct 2026 | 90,763,792 | 3,941,780 (+19 args) | 94,705,591 | pending |
| cmix-lex-transformer lexth11c | Neel Patel | 27 Sep 2026 | 95,836,613 | 3,477,137 | 99,313,750 | pending |
| zmix 1.0 | James Byrne | 14 Sep 2026 | 96,096,261 | — | — | pending |
| ex-girlfriend 2.0 | — | 18 Nov 2026 | 88,983,124 | 4,057,131 | 93,040,255 | not a candidate (limits, <1 %) |

**Practical target:** if cmix-neif 2.0 is accepted, L becomes 93,388,956 and the threshold becomes
**S ≤ 92,455,066** (−934 KB). This project must track the official L, not the LTCB list.

### 1.4 What the state of the art looks like (as of Nov 2026)

All recent winners are descendants of **cmix** (Byron Knoll) → **phda9** preprocessing (Rhatushnyak) →
**starlit** (article reordering, Margaritov) → **fast-cmix** → **fx-cmix / fx2-cmix** (Orav, Knoll) →
**cmix-lex** → **fx2-cmix-transformer** (Ivanov) → **cmix-neif** (Wölk). Common ingredients:

1. *Reversible enwik-specific preprocessing* (phda9 transforms: dictionary substitution of words, capital
   flags, XML/markup rewriting, entity handling).
2. *Article reordering* to put related articles next to each other (starlit; improved in fx2-cmix, cmix-lex, fx3-cmix).
3. *Bitwise context mixing* with hundreds of models (PAQ8-derived), PPMd as a sub-model, SSE/APM stages.
4. *Neural sequence models*: online LSTM (cmix), and since 2026 a **6M-parameter transformer pre-trained
   offline on GPUs** (enwik9 itself), quantised to 4-bit weights, appended to the binaries (~3 MB),
   run on one CPU core. cmix-neif adds a "semantic cache" over transformer states, template/value splitting
   of machine-generated census pages, offline-trained bit-LSTMs, and small reversible text rules
   (a/an, page-title repetitions, link texts inferable from targets).

Implication for this project: a from-scratch program cannot realistically reach ~92 MB without
building on (and correctly attributing) that open-source lineage. Our research should (a) build the
fundamentals and measurement infrastructure, (b) find *specific, measurable* improvements, and (c) test
whether such improvements transfer to a cmix-class model. See `docs/research/STRATEGY.md`.

## 2. Rules as displayed on hrules.htm (2026-11-22)

*Paraphrased; quotes in italics.*

* **Task:** publish `comp9.exe` that outputs `archive9.exe` given `enwik9`. Running `archive9.exe` with no
  input reproduces a 10^9-byte file `data9` identical to enwik9.
* **Size:** *S := length(comp9.exe/zip) + length(archive9.exe)*.
* **Relaxation:** a compressor `comp9a.exe` producing `archive9.bhm` plus a decompressor `decomp9.exe` may be
  submitted; then *S := length(comp9a.exe/zip) + 2×length(decomp9.exe/zip) + length(archive9.bhm)*; *"If
  comp9a.exe=decomp9.exe, the 2× can be reduced to 1×"*.
* **Source instead of binaries:** *"zip-files X.zip containing the source code and makefile, which create
  X.exe may be submitted."* *"C++, Python, and Assembler are accepted."*
* **Command-line options:** *"If command-line options for execution or compilation are necessary, their
  length is added to S."* (cmix-neif-beehive lists "+19" bytes of args.)
* **Platform:** Windows or Linux, x86 32/64-bit executables; *"without input from other sources (files,
  network, dictionaries, etc.)"*, *"without additional installations"*. Standard libraries for file I/O allowed.
* **Resources:** each program must run in *less than 70'000/T hours* (T = Geekbench 5 score) using *at most
  10GB RAM and 100GB HDD* for temporary files; *No GPU usage*. Test machines (as of 2021): Intel i7-1165G7
  (Windows, T≈1427 single-core → 49.05 h) and AMD Ryzen 7 3.6 GHz (Linux, T=1310 → 53.4 h). The main page
  summarises: *"≲50 hours using a single CPU core and <10GB RAM and <100GB HDD"*.
* **Process:** email to the committee with: link to archive, one-line run instruction, program names/versions/
  options, sizes, times and memory, test machine incl. Geekbench 5 score, links to executables and
  well-documented source under an **OSI license**, a document explaining the ideas. ≥30 days public comment.
* **Specialisation:** *"Compressors/decompressors do not have to be general purpose. They may be tuned
  specifically to this benchmark and are allowed to reject or fail on any input other than enwik9."*
* **Spirit clause:** decompressors *"(secretly) receiving any kind of 'outside' information are forbidden"*.
  Pre-trained weights are legitimate **only because they are embedded in, and counted in, the program size**.
* If an author breaks their own record within 30 days, the older submission is regarded as withdrawn.
* A miss of the 1 % criterion leaves L unchanged.

## 3. Inconsistencies found and the interpretation adopted

| Issue | Main page | Rules page / FAQ | Interpretation |
|---|---|---|---|
| Headline record | "about 100MB", L = 100,424,672 | rules header: "about 116MB"; "~230 byte" per €; "~1MB" | Rules-page text is stale; use L from the main page. |
| Time limit | "≲50 hours" single core | rules: 70,000/T h; FAQ: "100 hours on one i7 core… roughly 500'000/T hours" | FAQ text is out of date (an HTML-commented older rule said 100 h / 50,000/T). Use **70,000/T** with T of the *test machine* (≈49 h on the i7-1165G7). |
| Size of compressor | main page: S = S1 (comp) + S2 (archive) | rules: same, plus relaxation with 2×decompressor | Both count the compressor. Prefer the self-extracting-archive form: S = comp + archive9. |
| enwik9 size | "10^9 byte" | FAQ: "Enwik9 is 10^9 byte" | 1,000,000,000 bytes. |

## 4. Dataset

| File | Size | MD5 | SHA-1 | SHA-256 (computed locally) |
|---|---:|---|---|---|
| enwik8 | 100,000,000 | a1fa5ffddb56f4953e226637dabbb36a | 57b8363b814821dc9d47aa4d41f58733519076b2 | 2b49720ec4d78c3c9fabaee6e4179a5e997302b3a70029f30f2d582218c024a8 |
| enwik9 | 1,000,000,000 | e206c3450ac99950df65bf70ef61a12d | 2996e86fb978f93cca8f566cc56998923e7fe581 | 159b85351e5f76e60cbe32e04c677847a9ecba3adc79addab6f4c6c7aa3744bc |

MD5/SHA-1 from `textdata.html`; both files verified locally on 2026-11-22 by `scripts/download/fetch_datasets.py`.
Source: first 10^9 bytes of the English Wikipedia dump of 2006-03-03 (`enwiki-20060303-pages-articles.xml`).

Facts from `textdata.html`: UTF-8 XML; 243,426 article titles in enwik9, of which 85,560 are `#REDIRECT`;
bytes 0xC0, 0xC1, 0xF5–0xFF never occur; no control bytes except TAB (0x09) and LF (0x0A); line breaks only
at paragraph boundaries; markup is HTML-entity-escaped (`&lt;ref&gt;`, `&amp;`, `&quot;`); internal links
`[[title|anchor]]`, external links `[URL anchor]`. The FAQ estimates "about 75% clean text and 25%
'artificial' data".

**Consequence for transforms:** ~40 byte values are unused in enwik9, so reversible transforms can allocate
special tokens without escaping. Our token allocator (`src/transforms/tokens.hpp`) handles the general case.

## 5. Constraints this project designs for

| Constraint | Value used for planning |
|---|---|
| Runtime per program | ≤ 70,000/T h. Our dev box (Ryzen 5 2600X) has an unmeasured Geekbench 5 single-core score (likely ~1100–1200) → budget ≈ 60 h locally *only if* T is measured; we plan for ≤ 40 h to leave margin. |
| RAM | ≤ 10 GB (we target ≤ 9.5 GB peak working set). Dev box has 16 GB. |
| Disk | ≤ 100 GB temporary. Dev box has ~23 GB free → constrains enwik9 experiments. |
| Cores | 1 (single-threaded decompression). |
| GPU | Not at run time. (Offline pretraining of embedded weights is accepted practice per FAQ/winners.) |
| Size accounting | S = size(comp) + size(archive9). Any dictionary or weights must be inside the program. |
