# 04 — Statistical text modelling: from n-grams to context mixing

## 1. Markov / n-gram models
Predict x_i from the previous k symbols: P(x_i | x_{i-k..i-1}). Larger k = sharper predictions but
sparser statistics (most long contexts were never seen). Every serious text compressor is a
strategy for combining many k.

**Zero-frequency problem.** What probability for a symbol never seen in this context? Answers:
escape mechanisms (PPM), smoothing/back-off, or mixing with lower orders (CM).

## 2. PPM — Prediction by Partial Matching
Cleary & Witten (1984). Try the longest context first; if the symbol is new there, emit an
*escape* and fall back to a shorter context. Variants differ in escape estimation (PPMC, PPMD).
**PPMd** (Shkarin 2002) adds *information inheritance* and **SEE** (secondary escape estimation:
an adaptive model predicting the escape probability itself from small contexts). PPMd var. J
compresses enwik9 to 183,964,915 bytes (Mahoney's page). PPMd survives inside cmix as one of its
sub-models.

## 3. Context mixing (CM)
Instead of *choosing* one context, run many models and **combine** their predictions.

* **Bitwise prediction.** Predict each bit with probability p_i from model i.
* **Logistic mixing** (Mahoney, PAQ6+): in the logit domain, `p = σ(Σ w_i · logit(p_i))`.
  Update `w_i += η (y − p) logit(p_i)` — online gradient descent on code length. A neural
  network with one layer whose loss is exactly the compressed size.
* **Gated weights.** Weight sets selected by small contexts (bit position, match state, order-0
  byte) let the mixer learn *which models to trust where*.
* **Counters / state machines.** Each context slot stores either a probability with adaptive rate
  (our `Counter`: p += (y−p)/(n+1.5)) or a *bit-history state* (PAQ's nonstationary state machine)
  mapped to a probability by an adaptive StateMap. Bit histories generalise better (they learn
  e.g. "after 3 zeros and a one, a one is 70% likely" across all contexts).
* **SSE / APM.** Secondary estimation refines the final probability given (context, quantised p).
* **Match model.** Predicts from the most recent occurrence of the current long context.

**PAQ8** (Mahoney et al., 2002–) adds dozens of specialised models (words, sparse contexts, records,
indirect contexts, XML/text structure), 2-layer mixers and chains of APMs.
**lpaq1** (Mahoney 2007) is a minimal PAQ: orders 1–6, word, match, one mixer, two APMs — the
architecture our `hcm` follows (code written independently).
**paq8hp** (Rhatushnyak 2006–2009): PAQ8 + a large word dictionary tuned for enwik8; four Hutter
prize wins.
**cmix** (Knoll 2014–): PAQ8 models + PPMd + LSTM byte model + many mixers, ~2000 predictions per
bit; extremely slow (~600 µs/byte unconstrained); enwik9 107,963,380 (v21).
**phda9** (Rhatushnyak 2017–2019): enwik-specific preprocessing + CM; pre-prize baseline 116.67 MB.

## 4. Neural sequence models
LSTM byte models (cmix, `lstm-compress`), Transformer-XL models (Bellard's NNCP, v3.2 enwik9
106,632,363 bytes), and since 2026, **offline-pretrained** 6M-parameter transformers embedded in the
decompressor (fx2-cmix-transformer and descendants). Online learning (prequential) keeps the model
cost implicit; offline pretraining moves the cost into the program size (~3–4 MB, counted).

## 5. Components that can be implemented and tested independently
This is the menu for Track C, ordered roughly by expected value per unit of work for `hcm`:

1. Bit-history state machines + StateMaps instead of direct counters.
2. Two mixer layers / multiple weight-set selectors; final APM chain.
3. Sparse and skip contexts (e.g. bytes 2–3 back, ignoring byte 1).
4. Word model refinements: word position, previous-word + current, case-insensitive vs. not.
5. Indirect contexts (what followed the last occurrence of this context).
6. XML / wiki-markup structural contexts (inside `[[...]]`, inside `{{...}}`, column in table).
7. PPMd sub-model.
8. Small LSTM / attention model (expensive; last).

## 6. Formatting context and prediction
A key question in this project: does knowing *formatting state* (sentence start, inside link,
inside heading) improve character prediction? CM models can learn it if the state is visible in
the context window; transforms can make it visible explicitly (markers) or remove its symbols
entirely (folding). Measured in EXP-0002+.

## References
* J. G. Cleary, I. H. Witten, "Data Compression Using Adaptive Coding and Partial String Matching", IEEE Trans. Comm., 1984.
* D. Shkarin, "PPM: one step to practicality", DCC 2002.
* M. V. Mahoney, "Adaptive Weighing of Context Models for Lossless Data Compression", Florida Tech. TR CS-2005-16, 2005.
* M. Mahoney, lpaq1 / paq8 sources and *Data Compression Explained*.
* B. Knoll, cmix, https://github.com/byronknoll/cmix.
* F. Bellard, "NNCP v2: Lossless Data Compression with Transformer", 2021, https://bellard.org/nncp/.
