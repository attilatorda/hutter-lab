# 03 — Dictionary and sequence compression

## 1. Why dictionaries work
Text repeats at many scales: letters within words, words, phrases ("United States"), whole
template blocks (`<revision>\n      <id>`), and near-duplicate documents. Dictionary methods replace
a repeated string by a short reference. They exploit *exact* repetition; statistical models
exploit *probabilistic* regularity. Strong compressors combine both (PAQ/cmix "match model").

## 2. LZ77 and descendants
**LZ77** (Ziv & Lempel 1977): emit (distance, length, next char) references into a sliding window
of recent text. Decoder just copies — very fast.
**LZSS** (Storer & Szymanski 1982): a flag bit chooses literal vs. (distance, length), avoiding
wasted literals after matches.
**DEFLATE** (gzip/zlib): LZSS with a 32 KB window + Huffman coding of literals/lengths and distances.
**LZMA** (xz/7-Zip): large windows (up to 1.5 GB), optimal parsing, and *binary arithmetic coding
with context modelling* of literals and match state — it is half an LZ and half a CM coder.
**Zstandard / Brotli**: modern LZ77 with tANS/Huffman; Brotli ships a ~120 KB static dictionary of
web text (a two-part code whose model is in the decoder — exactly what the Hutter rules count).

*(measured, enwik7)*: gzip −9 3,685,289; xz −9e 2,720,256; brotli q11/w24 2,704,839 bytes.

**Weaknesses.** LZ codes *one* earlier occurrence; it cannot average evidence from many contexts.
Parsing decisions are greedy or heuristic. Literals are coded with weak models (except LZMA).

## 3. LZ78 / LZW
**LZ78** builds an explicit phrase dictionary: each new phrase = an existing phrase + one char.
**LZW** (Welch 1984) drops the explicit char by pre-seeding single bytes. Simple and adaptive but
the dictionary grows with poor phrases; compression on text is worse than LZ77 variants.

## 4. Static, semi-static and adaptive dictionaries for text
* **Static** dictionary inside the decompressor (Brotli, paq8hp's 44K-word dictionary in the Hutter
  entries, cmix's `english.dic`). Cost counted in the program size.
* **Semi-static**: choose the dictionary from the input, transmit it in the header (our
  `dict:` stage). Two-part MDL trade-off.
* **Adaptive**: implicit dictionary built while decoding (LZ, or a CM word model).

Word-based dictionary preprocessing (WRT, Skibiński/Grabowski/Deorowicz 2005; used in paq8hp,
phda9, cmix) replaces words with 1–3-byte codewords. It helps CM compressors mostly by
**lengthening the effective context**: an order-4 context over codewords spans 2–4 words.

**Choosing entries.** Frequency alone is wrong: the right criterion is the net saving
`f·(len − codelen) − cost_of_entry`, and for context models the *ordering* (which words share
code prefixes) matters too — paq8hp groups words by morphology and semantics so code bytes become
informative contexts. Our `dict:freq` vs `dict:alpha` stages probe this ordering effect.

## 5. Levels of repetition
| level | example in enwik | tool |
|---|---|---|
| character n-grams | `tion`, `the ` | order-k contexts |
| words | `which`, `[[United States]]` | word models, dictionaries |
| phrases | `in the [[United States]]` | match model, LZ |
| markup blocks | `</text>\n    </revision>\n  </page>\n  <page>\n    <title>` | match model, XML models |
| documents | near-duplicate stub articles, census-template town pages | article reordering, templates (cmix-neif) |

## 6. Repeated-sequence detection
Suffix arrays / suffix trees find all repeats in O(n); hash chains find recent ones cheaply.
Our CM's match model hashes the last 6 bytes, verifies the candidate, and predicts the next bit
from the longest recent match — the statistical analogue of LZ77.

## References
* J. Ziv, A. Lempel, "A Universal Algorithm for Sequential Data Compression", IEEE Trans. IT, 1977; "Compression of Individual Sequences via Variable-Rate Coding", 1978.
* J. A. Storer, T. G. Szymanski, "Data Compression via Textual Substitution", JACM, 1982.
* T. A. Welch, "A Technique for High-Performance Data Compression", Computer, 1984.
* P. Deutsch, RFC 1951 (DEFLATE), 1996. I. Pavlov, LZMA SDK. RFC 7932 (Brotli), 2016. RFC 8878 (Zstandard), 2021.
* P. Skibiński, Sz. Grabowski, S. Deorowicz, "Revisiting dictionary-based compression", Software—Practice & Experience 35(15), 2005.
