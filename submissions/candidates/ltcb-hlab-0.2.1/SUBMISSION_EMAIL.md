# Draft email to Matt Mahoney (Large Text Compression Benchmark)

**From:** Attila Torda <attila.torda@proton.me>
**To:** mattmahoneyfl@gmail.com
**Subject:** LTCB submission: hlab 0.2.1 (CM + reversible text transforms)

---

Hello Matt,

I'd like to submit a result for the Large Text Compression Benchmark.

- **Program:** hlab 0.2.1 — bitwise context mixing (orders 0–6, word, word bigram, wiki-structure,
  sparse and case-folded contexts, per-slot bit histories, match model, two mixers, two APM stages)
  preceded by reversible text transforms (word capitalisation flags, newline+indentation tokens,
  and a 12,000-word alphabetically ordered dictionary stored in the archive).
- **Download (source zip):** https://github.com/attilatorda/hutter-lab/raw/v0.2.1/submissions/candidates/ltcb-hlab-0.2.1/hlab-0.2.1-src.zip
  (project page: https://github.com/attilatorda/hutter-lab, MIT license)
- **enwik8:** 19,135,536 bytes
- **enwik9:** 159,622,569 bytes
- **Decompressor size:** 38,692 bytes (zip of the C++ source; build command in BUILD.txt)
- **Total (enwik9 + decompressor):** 159,661,261 bytes
- **Options:** `hlab pack "case:word+space:nl:8+dict:alpha:12000" cm:26:31 enwik9 enwik9.hl`;
  decompression takes no options: `hlab unpack enwik9.hl enwik9.out`
- **Time (enwik8):** compression 336 s, decompression 329 s; memory 3,249 / 3,215 MiB
- **Time (enwik9):** compression 3,261 s (54 min), decompression 3,259 s (54 min) (single thread)
- **Memory (enwik9):** 4,544 MiB compression, 4,773 MiB decompression (peak working set)
- **Test machine:** AMD Ryzen 5 2600X (6 cores), 16 GB RAM, Windows 10 Pro 64-bit, g++ 13.2 (MinGW-w64), -O2

Decompression was verified by SHA-256 against the original enwik9 and enwik8. The archives are
portable: Windows (MinGW-w64 g++ 13.2) and Linux (g++ 13.5) builds of this source produce identical
archives and decode each other's.

Best regards,
Attila Torda
attila.torda@proton.me

---

Notes before sending:
1. The rules require the program to be freely downloadable: the link above works once the
   GitHub repository is public and the tag v0.2.1 is pushed. Check it in a private browser window
   before sending.
2. The memory use is above the 1,800 MB the rules suggest for comparability (not a requirement).
3. This replaces the 0.2 draft (submissions/candidates/ltcb-hlab-0.2/), whose archives decode only
   with the same C library (see PORTABILITY.md).
