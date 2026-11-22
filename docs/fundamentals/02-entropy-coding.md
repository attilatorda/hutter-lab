# 02 — Entropy coding

Entropy coders turn a model's probabilities into bits. Implemented in this repository:
static canonical Huffman (`src/entropy/huffman.*`) and a binary arithmetic coder
(`src/entropy/arith.hpp`). Measurements are from EXP-0001.

## 1. Fixed-length coding
Every symbol gets ⌈log2 |alphabet|⌉ bits. No model, no gain unless the alphabet is smaller than
the symbol width (e.g. 5 bits for 26 letters). Baseline only.

## 2. Huffman coding (static)
**Idea.** Repeatedly merge the two least probable symbols; the merge tree gives an optimal
*prefix* code with integer code lengths. Expected length L satisfies H ≤ L < H + 1 bits/symbol.

**Cost.** O(n log n) to build for n distinct symbols; encoding/decoding is a table lookup.
**Side information.** The code (lengths) must be sent: 128 bytes here (256 × 4-bit lengths).
**Weakness.** Integer lengths: a symbol with p = 0.95 still costs 1 bit (ideal 0.074). Text has
many such near-certain events (space after comma, `u` after `q`), so Huffman wastes bits exactly
where a smarter model would make symbols almost free. It also cannot use context unless you
build a separate code per context (and pay for each table).

**Length limiting.** Our implementation limits codes to 15 bits by flattening the frequency
distribution (f → ⌊f/2⌋ | 1) and rebuilding until the limit holds — simple and adequate; the
package-merge algorithm would be optimal.

## 3. Canonical Huffman
Only code *lengths* are transmitted; codes are assigned in (length, symbol) order, as in DEFLATE.
This shrinks the header and enables fast table decoding. Our decoder is the `puff.c`-style
canonical walk (one bit at a time; plenty fast for experiments).

## 4. Adaptive Huffman (FGK / Vitter)
Updates the tree after every symbol, no header. Historically important; in practice superseded by
adaptive arithmetic coding, which is simpler to make adaptive and has no integer-length loss.
Not implemented (low expected value; documented for completeness).

## 5. Arithmetic coding
**Idea.** Represent the whole message as a sub-interval of [0, 1): each symbol narrows the
interval in proportion to its probability. The final width is Π p(x_i), so ≈ Σ -log2 p(x_i) bits
suffice — fractional bits per symbol, within ~2 bytes of the ideal for the whole file.

**Binary arithmetic coding** (our choice, as in PAQ/cmix): decompose each byte into 8 binary
decisions (MSB first). The model then predicts one bit at a time with a single probability, which
makes context mixing natural (mixing two numbers is easy; mixing 256-symbol distributions is not).

Our coder keeps a 32-bit interval [x1, x2], splits it at x1 + (x2 - x1)·p, and shifts out the
leading byte whenever x1 and x2 agree on it ("carry-less" design). Probabilities have 16-bit
precision and are clamped to [32, 65504]/65536, bounding the cost of a confident mistake at ~11 bits.

*(measured)* adaptive order-0 arithmetic coding beats static Huffman on every text file:
enwik7 6,270,190 vs 6,413,242 bytes (−2.2%), alice29 86,779 vs 87,833 (−1.2%). On random data the
adaptive coder loses slightly (1,000,523 vs 1,000,139 bytes): it pays to learn a flat distribution.

## 6. Range coding
Arithmetic coding with byte-wise renormalisation and integer arithmetic (Martin 1979; Subbotin's
carry-less variant). Equivalent compression; our binary coder is effectively a binary range coder.
Multi-symbol range coding with frequency tables (e.g. LZMA's literal coder is binary, PPMd uses
multi-symbol) is a speed trade-off, not a compression gain.

## 7. ANS / rANS / tANS
Asymmetric numeral systems (Duda 2009–2013) encode into a single integer state x; for symbol s with
quantised frequency f_s out of M: x' = ⌊x/f_s⌋·M + c_s + (x mod f_s). Compression equals
arithmetic coding with static (or blockwise) frequencies; decoding is very fast and SIMD friendly
(zstd's FSE = tANS). Caveat: rANS encodes in *reverse* order (LIFO), which is awkward for adaptive
bitwise models where the decoder must see the same probabilities in forward order — encoders
buffer the probabilities and encode backwards. For a Hutter-style model-bound compressor, coder
speed is irrelevant (the model dominates runtime by >100×), so ANS brings no benefit here.
Status: documented; implementation deferred (no expected size gain).

## 8. Context-dependent entropy coding
Any coder becomes more powerful when the distribution depends on context. *(measured, enwik7)*:

| coder | context | bytes | bpb |
|---|---|---:|---:|
| huff0 | none (static) | 6,413,242 | 5.131 |
| ac0 | none (adaptive) | 6,270,190 | 5.016 |
| ac1 | previous byte | 4,723,029 | 3.778 |
| ac2 | previous 2 bytes | 3,816,178 | 3.053 |
| cm (hcm v1) | orders 0–6, word, match, mixed + SSE | 2,291,752 | 1.833 |

The jump from ac2 to cm (−40%) is pure modelling: same arithmetic coder.

## 9. Comparison

| method | compression | speed | memory | complexity | adaptivity |
|---|---|---|---|---|---|
| fixed-length | none | fastest | none | trivial | — |
| static Huffman | H ≤ L < H+1 per symbol | very fast | tiny | low | needs header |
| canonical Huffman | same, smaller header | very fast | tiny | low | needs header |
| adaptive Huffman | ~static Huffman | slow | small | medium | yes |
| arithmetic / range | ≈ model cross-entropy | medium | tiny | medium | natural |
| rANS / tANS | ≈ arithmetic with quantised static freqs | fastest decode | tables | medium | blockwise |

**Takeaway for the project.** Use binary arithmetic coding for all serious experiments. Keep
Huffman as a "weak coder" probe: transforms that only help Huffman are compensating for coding
inefficiency, not discovering structure.

## References
* D. A. Huffman, "A Method for the Construction of Minimum-Redundancy Codes", Proc. IRE, 1952.
* J. S. Vitter, "Design and Analysis of Dynamic Huffman Codes", JACM 34(4), 1987.
* I. H. Witten, R. M. Neal, J. G. Cleary, "Arithmetic Coding for Data Compression", CACM 30(6), 1987.
* G. N. N. Martin, "Range encoding", Video & Data Recording Conf., 1979.
* J. Duda, "Asymmetric numeral systems", arXiv:0902.0271 (2009); arXiv:1311.2540 (2013).
* L. L. Larmore, D. S. Hirschberg, "A fast algorithm for optimal length-limited Huffman codes", JACM 1990.
