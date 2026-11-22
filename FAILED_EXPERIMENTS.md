# Failed experiments and negative results

Negative results are kept on purpose: they record which assumptions were wrong.

## F1. Capitalisation markers as a gain for strong models (EXP-0002)
* **Assumption:** marking capitals and lowercasing words lets the model share statistics, so the
  marker cost is recovered.
* **Result:** hcm on enwik7 loses 0.19% (`case:word`) to 0.61% (`case:pred:3`); ac2 loses 1.3–1.5%.
* **Why:** markers consume context; the CM word model is already case-insensitive; large data lets
  the model learn both forms.
* **Could work elsewhere:** LZ-family coders (gzip/xz gain up to 0.8%); small inputs (alice29 −0.35%
  under hcm). Retest inside a cmix-class model, whose context set differs.

## F2. Punctuation-space and sentence-boundary folding for strong models (EXP-0002)
* **Assumption:** `, ` and `. ` + capital are redundant pairs; folding them saves the redundancy.
* **Result:** hcm +0.09…+0.19%; only order-0 coders gain (≤0.5%).
* **Why:** an arithmetic-coded context model already spends ~0.1 bit on the predictable space; the
  fold removes a useful context byte. The prompt's idea is correct about *redundancy* but that
  redundancy is already nearly free under a good model.
* **Could work elsewhere:** symbol-wise coders (Huffman, tANS) and fast compressors.

## F3. Side-stream exceptions (`punct:side`) (EXP-0002)
Worst variant for every context coder (D5). Keep exceptions inline, next to their context.

## F4. Case-folded contexts inside hcm (FOLD flag) (enwik6)
+0.25% alone, ≈0 in combination. Redundant with the case-insensitive word model.

## F5. Dictionaries on small inputs (EXP-0002)
4096-word dictionary: hcm +6.0% (alice29), +6.0% (lcet10), +2.8% (enwik6). Header (word list)
cost dominates below ~10 MB. A static dictionary inside the decompressor (counted once) changes
this trade-off for enwik9.

## F6. Frequency-ordered dictionary codes for CM (EXP-0002)
+0.22% on enwik7 under hcm where alphabetical order gives −0.46% (D6).

## F7. Building third-party CM baselines locally (lpaq1)
Not a compression failure: compiling and running downloaded third-party source was blocked by the
session's permission policy, so lpaq1/paq8/cmix numbers are not available locally. Published
figures from Mahoney's LTCB are used for context instead.

## F8. Explicit capitalisation-state context inside hcm (CAPS flag 32) (enwik6)
* **Hypothesis:** `case:pred` hurts CM because visible capitals carry word-class information
  (proper noun vs common word); exposing "current/previous word capitalisation state" as a context
  should therefore help on raw text.
* **Result:** no gain: flags 32 +10 B (240,458 vs 240,448); on top of flags 31 +222 B (229,573 vs
  229,351). On case-transformed text it hurts (+412 B, +422 B).
* **Conclusion:** hypothesis not supported; hcm already uses the raw capitals adequately. Next
  candidate explanation: implicit capitalisation merges order-n contexts *after* proper nouns with
  those after homographic common words ("Bill"/"bill"). Untested.
