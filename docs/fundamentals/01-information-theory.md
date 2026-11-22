# 01 — Information theory for practical compression

This note explains the quantities that govern lossless compression, first in plain language, then
formally, then what they mean for this project. Numbers marked *(measured)* come from
`hlab stats` and EXP-0001 in this repository.

## 1. The one idea: compression = prediction + coding

A lossless compressor does two separable jobs:

1. **Modelling** — before each symbol, assign a probability distribution `P(next symbol | everything seen so far)`.
2. **Coding** — spend `-log2 P(actual symbol)` bits on the symbol that actually occurs.

Arithmetic coding (see `02-entropy-coding.md`) performs step 2 within a tiny fraction of a bit
of the ideal for the *whole file*. So the total size is essentially

    size(bits) ≈ Σ_i  -log2 P_model(x_i | x_<i)

and **all remaining gains come from better prediction**. This is why the Hutter Prize equates
compression with intelligence: a smaller file proves the model assigned higher probability to
what actually happened.

Practical consequence for this project: a transform (e.g. capitalization markers) can only help
if it lets the *model* predict better or more cheaply. It cannot beat the coder; and a model that
already predicts what the transform removes gains nothing from it.

## 2. Entropy

**Plain language.** Entropy measures average surprise. A fair coin: 1 bit per toss. A coin that
lands heads 99% of the time: you are rarely surprised, ~0.08 bits per toss.

**Formal.** For a random variable X with distribution p:

    H(X) = - Σ_x p(x) log2 p(x)          (bits per symbol)

**Source coding theorem (Shannon 1948).** No uniquely decodable code can have expected length
below H(X) per symbol, and codes exist within 1 bit of it per symbol (Huffman), or within an
arbitrarily small overhead per symbol when coding long blocks (arithmetic coding).

**Order-0 entropy of real data *(measured, enwik7)*:** H0 = 5.0993 bits/byte → 6,374,151 bytes for
10 MB. Static Huffman achieved 6,413,242 bytes (0.6% above the order-0 bound: integer code lengths
plus a 128-byte table), adaptive order-0 arithmetic coding 6,270,190 bytes — *below* the static
H0 bound, because an adaptive model tracks local statistics that a single global histogram misses.
H0 is a property of a *model* (i.i.d. bytes), not of the file.

## 3. Conditional and joint entropy, entropy rate

**Conditional entropy** H(X | Y) = - Σ p(x, y) log2 p(x | y): the uncertainty left about X once Y is known.
**Joint entropy** H(X, Y) = H(Y) + H(X | Y) (chain rule).

For text, condition on the previous k bytes. *(measured, enwik7)*:

| model | bits/byte |
|---|---:|
| H0 (no context) | 5.099 |
| H(X \| previous byte) | 3.867 |
| H(X \| previous 2 bytes) | 3.051 |
| our CM (orders 0–6 + words + match, adaptive, model cost included) | 1.833 |

The empirical conditional entropies are *optimistic* for large k: they ignore the cost of
describing the model (with 2 bytes of context there are 65,536 distributions to learn). Adaptive
coders pay that cost implicitly while learning; this is why ac2 (3.053 bpb measured) almost exactly
matches H2 here but a static order-6 table would look far better on paper than it codes.

The **entropy rate** of a source is lim_{n→∞} H(X_1..X_n)/n — the best achievable bits/symbol given
unbounded context. Shannon (1951) estimated ~0.6–1.3 bits/character for English from human
prediction experiments. The Hutter FAQ quotes "Shannon's lower estimate suggests that humans might be
able to compress enwik9 down to 75MB". Current machine record on enwik9: ~0.80 bits/byte (100.4 MB),
best pending ~0.75 bpb.

## 4. Cross-entropy, KL divergence and why mixing works

If data follow p but we code with model q, the average code length is the **cross-entropy**

    H(p, q) = - Σ p(x) log2 q(x) = H(p) + D_KL(p || q)

The excess D_KL(p‖q) ≥ 0 is exactly the price of a wrong model. Context mixing (PAQ, cmix) trains
the mixer weights by gradient descent on -log2 q(actual) — i.e. it directly minimises cross-entropy,
online. That is the most important design principle of modern compressors: *optimise the code
length itself*, not a proxy.

## 5. Mutual information

I(X; Y) = H(X) - H(X | Y) — how many bits knowing Y saves on X. *(measured)* the previous byte is
worth 5.099 - 3.867 = 1.23 bits of information about the next byte in enwik7; the second
previous byte adds 0.82 more.

Uses in this project:
* A transform is promising when it **increases** mutual information between the symbol and the
  contexts a model can see (e.g. case folding makes "The" and "the" share statistics), or
  removes symbols whose information is already implied by context (e.g. a space after a comma).
* Article reordering (starlit) increases MI between *neighbouring* articles.

## 6. Redundancy in natural language

Redundancy = log2|alphabet| - entropy rate. With 8-bit bytes and ≈1 bit/byte entropy rate,
English Wikipedia is ~87% redundant. Sources of redundancy, from cheap to expensive to exploit:

| kind | example | exploited by |
|---|---|---|
| symbol frequencies | `e` common, `\x7f` absent | order-0 coding |
| local spelling | `q` → `u`, `th` → `e` | order-1..4 contexts |
| words & morphology | "information", "-tion" | word models, dictionaries |
| formatting conventions | `, ` (95.4% of commas, *measured*), `. ` + capital | contexts, transforms |
| exact repetition | templates, XML tags, repeated links | LZ / match models |
| syntax & semantics | agreement, topic, facts | large neural / CM models |
| cross-document structure | similar articles, category lists | reordering, long-range models |

## 7. Minimum description length (MDL) and two-part codes

MDL (Rissanen): choose the model M minimising L(M) + L(data | M). The Hutter Prize literally
scores this: the decompressor (model) size plus the archive (data given model). Consequences:

* A dictionary or pre-trained weights are "free" only if the bytes they save in the archive exceed
  their own size inside the program. (fx2-cmix-transformer added ~2.9 MB of weights to save ~12 MB.)
* For transforms: header data (token tables, learned context lists, dictionaries) must be counted.
  Our transforms store all of it in-stream so measured sizes include it.

Two equivalent ways to pay for a model: **two-part** (send the model, then the data: static
Huffman's 128-byte table) or **prequential/adaptive** (learn as you go: arithmetic coding with
adaptive counters). For large data the adaptive route usually wins because the model is never
transmitted explicitly — its cost is the learning period.

## 8. Kolmogorov complexity — the ideal and its limits

K(x) is the length of the shortest program that outputs x. It is the ultimate compression, but:

* K is **uncomputable**; it can only be approximated from above (every compressor gives an upper bound).
* It is defined up to an additive constant depending on the programming language.
* Under resource limits (the Hutter Prize's 10 GB / ~50 h), the relevant quantity is a
  *resource-bounded* complexity — the programs must be fast enough, which rules out many "short
  but slow" descriptions.

## 9. Identifying patterns vs. encoding them efficiently

These are different problems and should be measured separately:

* **Pattern identification** is the model's job: which contexts predict what. Measured by the
  model's cross-entropy (bits per byte).
* **Efficient encoding** is the coder's job: turning probabilities into bits. Measured by coding
  overhead relative to Σ -log2 p. Arithmetic coding makes this overhead negligible; Huffman does not
  when probabilities are high (a symbol with p = 0.99 still costs ≥ 1 bit — e.g. every space after
  a comma).

Many classic "clever representation" ideas (folding `, ` into one symbol, capitalisation markers)
mainly fix **coder** inefficiency of symbol-wise codes or the **context horizon** of short-context
models. Against an arithmetic-coded high-order mixing model, the expected gain is much smaller —
this project measures exactly how much (EXP-0002 onward).

## References

* C. E. Shannon, "A Mathematical Theory of Communication", Bell Sys. Tech. J. 27, 1948.
* C. E. Shannon, "Prediction and Entropy of Printed English", Bell Sys. Tech. J. 30, 1951.
* T. M. Cover, J. A. Thomas, *Elements of Information Theory*, 2nd ed., Wiley, 2006.
* J. Rissanen, "Modeling by shortest data description", Automatica 14, 1978.
* M. Li, P. Vitányi, *An Introduction to Kolmogorov Complexity and Its Applications*, 3rd ed., 2008.
* M. Mahoney, *Data Compression Explained*, http://mattmahoney.net/dc/dce.html.
* G. Delétang et al., "Language Modeling Is Compression", ICLR 2024 (listed on the prize page).
