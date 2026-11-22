# Draft email to Matt Mahoney (Large Text Compression Benchmark)

**To:** mattmahoneyfl@gmail.com
**Subject:** LTCB submission: hlab 0.2 (CM + reversible text transforms)

---

Hello Matt,

I'd like to submit a result for the Large Text Compression Benchmark.

- **Program:** hlab 0.2 — bitwise context mixing (orders 0–6, word, word bigram, wiki-structure,
  sparse and case-folded contexts, per-slot bit histories, match model, two mixers, two APM stages)
  preceded by reversible text transforms (word capitalisation flags, newline+indentation tokens,
  and a 12,000-word alphabetically ordered dictionary stored in the archive).
- **Download / source:** {{PUBLIC_URL}} (MIT license)
- **enwik8:** 19,135,536 bytes
- **enwik9:** 159,622,558 bytes
- **Decompressor size:** 37,803 bytes (zip of the C++ source; build command in BUILD.txt)
- **Total (enwik9 + decompressor):** 159,660,361 bytes
- **Options:** `hlab pack "case:word+space:nl:8+dict:alpha:12000" cm:26:31 enwik9 enwik9.hl`;
  decompression takes no options: `hlab unpack enwik9.hl enwik9.out`
- **Time (enwik8):** compression 405 s, decompression 406 s; memory 3,208 / 3,240 MiB
- **Time (enwik9):** compression 3,835 s (64 min), decompression 3,609 s (60 min) (single thread)
- **Memory (enwik9):** 4,287 MiB compression, 4,683 MiB decompression (peak working set)
- **Test machine:** AMD Ryzen 5 2600X (6 cores), 16 GB RAM, Windows 10 Pro 64-bit, g++ 13.2 (MinGW-w64), -O2

Decompression was verified by SHA-256 against the original enwik9 and enwik8.

Best regards,
{{YOUR_NAME}}

---

Notes before sending:
1. The rules require the program to be freely downloadable: publish the source (e.g. a public
   GitHub repository) and put the link in {{PUBLIC_URL}}.
2. The memory use is above the 1,800 MB the rules suggest for comparability (not a requirement).
