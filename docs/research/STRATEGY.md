# Research strategy (as of 2026-11-22)

## Where the frontier is
* Official record: 100,424,672 bytes (fx2-cmix-T). Threshold: ≤ 99,420,425.
* Pending, likely to become the record: cmix-neif 2.0 at 93,388,956 → threshold ≈ 92.46 MB.
* These systems are the product of ~20 years of PAQ/cmix engineering plus GPU-pretrained
  transformers. Each run takes ~50 h on one core and ~10 GB RAM.

## Honest assessment
A from-scratch compressor written in one research program will not approach 92 MB. On this machine
(Ryzen 5 2600X, 16 GB) a single full enwik9 run of a cmix-class model costs ~2 days of the only
suitable CPU. So the project optimises for **information per CPU-hour**:

1. Build reliable measurement infrastructure and a fast, understandable CM baseline (`hcm`).
2. Test the original "stateful text" ideas rigorously and cheaply (enwik6/7, then enwik8), against
   weak and strong coders, and identify which effects survive a strong model.
3. Look for improvements that are *orthogonal* to what cmix-class models already do — candidates:
   * structural/metadata modelling of the XML page headers (ids, timestamps, contributors);
   * learned, data-driven transforms whose side information is tiny (`case:pred`-style);
   * article reordering / clustering signals;
   * representation choices that a pretrained transformer benefits from (tokenisation).
4. Only then port the surviving ideas into the open-source record holders (fx2-cmix lineage, OSI
   licensed) and measure on enwik8 → enwik9. Any submission would be a derivative with attribution.

## Staging rules
* enwik6 (1 MB) for smoke tests, enwik7 (10 MB) for decisions, enwik8 (100 MB) for confirmation,
  enwik9 only for frozen candidates.
* Every idea is measured against: huff0 (coder-limited), ac2 (short-context), hcm (strong), xz.
* A transform is "promising for Hutter" only if it helps the strongest available model.
