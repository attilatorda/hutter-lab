# 05 — Reversible data transformations

A transform T is useful if size(C(T(x))) + size(header) < size(C(x)) for the downstream coder C.
It never adds information; it can only re-express it in a form C models better. The effect is
therefore **coder-dependent**, which is why this project measures every transform against
several coders (Huffman, adaptive order-0/2, CM, gzip, bzip2, xz).

## 1. Burrows–Wheeler Transform (BWT)
Sort all rotations of the block; output the last column (plus the index of the original). Symbols
followed by similar contexts become adjacent, so the output has long runs and a strongly skewed
local distribution. Inverse in O(n) via the LF mapping. bzip2 = BWT + MTF + RLE + Huffman
(*measured*, enwik7: 2,916,026 bytes). Limits: block-based (bzip2 uses 900 KB), and it destroys the
sequential order that CM models exploit, so BWT is not used inside top Hutter entries.

## 2. Move-to-front (MTF) and run-length encoding (RLE)
MTF replaces a symbol by its rank in a recency list: after BWT, most ranks are 0/1. RLE collapses
runs. Both are cheap "decorrelators" for weak order-0 coders; CM learns their effect directly.

## 3. Delta coding
Replace values by differences (numbers, timestamps, sorted ids). In enwik, page/revision ids and
timestamps are monotone-ish sequences in the XML headers — a structural, numeric version of delta
coding is a Track F candidate (cmix-neif predicts revision ids from page ids).

## 4. Tokenisation and dictionary substitution
Word/subword tokenisation changes the symbol alphabet; dictionary substitution (WRT-style) maps
frequent words to short codes. For CM this mainly extends context reach per byte. See
`03-dictionary-and-sequence-compression.md` and our `dict:` stage.

## 5. Capitalisation transforms
Case folding with markers (capital flag before a lowercased word) appears in WRT/XWRT, paq8hp and
phda9 preprocessing ("capital conversion"). It merges statistics of "The"/"the". Cost: one marker
symbol per capitalised word, and the marker occupies a context slot. Our `case:` stage explores
five grammars, including a data-driven inversion of marker meaning (`case:pred`).

## 6. Punctuation/space folding and sentence boundaries
Folding ", " into one symbol removes a near-certain event. For a Huffman coder this saves up to one
bit-plus per comma; for an arithmetic-coded context model the space after a comma already costs
~0.1 bit, so the gain must come from elsewhere (e.g. one fewer byte of context consumed).
Our `punct:` and `sent:` stages compare token, exception-token and side-stream exception encodings.

## 7. Structural / XML-aware transforms
Separate markup from text (XMill, Liefke & Suciu 2000), or replace repeated tag sequences with
tokens. enwik's per-page header block is highly regular (`<page>`, `<title>`, `<id>`,
`<revision>`, `<timestamp>`, `<contributor>` ...). Our `space:nl` stage folds newline+indentation.
Bigger idea: split the stream into "metadata" and "text" streams and model each separately
(cmix-neif does this for metadata and census templates).

## 8. Unicode normalisation
NFC/NFD normalisation is **not** reversible in general (several byte sequences map to one form),
so it can only be used with an exception mechanism that records the original form. enwik9 is
valid UTF-8 (bytes 0xC0, 0xC1, 0xF5–0xFF never occur), which also means ~13 byte values are free
for use as tokens. Our transforms treat bytes ≥ 0x80 as opaque non-letters.

## 9. How transforms change statistics
* **Alphabet change**: new tokens enlarge the alphabet; folding removes symbols.
* **Length change**: fewer symbols means fewer coding events (good for Huffman) but each carries
  more information.
* **Context displacement**: a marker inserted before a word pushes real characters out of a
  fixed-order context (bad for order-k models); folding pulls them in (good).
* **Statistics merging**: case folding and dictionary codes make different surface forms share
  model statistics (good when they share behaviour, bad when they do not — e.g. "Apple"/"apple").

## 10. Requirements for a valid transform in this repository
1. Exact inverse on *every* byte string (not only "text"): tested by property and fuzz tests.
2. Self-describing header with stage id and version; all learned data stored in-stream.
3. Defined errors: malformed streams raise `FormatError`, never crash.
4. Measured against several coders before any claim is made.

## References
* M. Burrows, D. J. Wheeler, "A Block-sorting Lossless Data Compression Algorithm", SRC-124, 1994.
* P. Fenwick, "Block Sorting Text Compression", ACSC 1996.
* H. Liefke, D. Suciu, "XMill: an efficient compressor for XML data", SIGMOD 2000.
* P. Skibiński, Sz. Grabowski, S. Deorowicz, "Revisiting dictionary-based compression", SPE 2005.
* J. Abel, W. Teahan, "Universal text preprocessing for data compression", IEEE Trans. Computers 54(5), 2005.
