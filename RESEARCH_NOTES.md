# Research notes

Running notebook: open questions, interpretations, and the prioritised queue. Newest first.

## 2026-11-22 — session 1

### State of play
* Infrastructure complete for M0–M3; M4 (original text ideas) measured individually; M5 coders
  implemented (Huffman, arithmetic, order-k, CM); M6 (dictionary) and M8 (combinations) started.
* The Hutter frontier moved a lot in 2026 (record 100.42 MB; pending 93.39 MB with pretrained
  transformers). See docs/hutter-prize/RULES_AND_RECORD.md.

### Interpretation of the "stateful text representation" question
*Can a stateful text representation make natural language more predictable while introducing less
metadata than the redundancy it removes?*
* **For coders without fractional bits or long contexts: yes.** Learned implicit capitalisation,
  comma folding and dictionaries all pay for themselves under order-0 Huffman.
* **For strong adaptive context models: mostly no.** The redundancy these transforms remove is
  already ~free under arithmetic coding with good contexts, while the transforms cost context
  (markers) or hide informative surface cues (implicit capitals). Exceptions so far: whitespace-run
  folding and spelling-ordered dictionaries.
* So the useful version of the idea is not "remove predictable symbols" but **"make the context a
  model sees more informative per byte"** — dictionary codes that preserve spelling order, tokens
  that compress long fully-determined runs, and model contexts that expose structural state (the
  TEXT feature of hcm gained 1.4% on enwik6 without changing the data at all).

### Open questions
1. Why does `case:pred` hurt CM more than explicit markers? Test: give hcm a context feature
   "current word started with a capital" on raw text and see if it gains (would show capitals carry
   word-class information).
2. Does D2 (case folding helps CM only on small data) hold on enwik8? (EXP-0006 queued.)
3. Dictionary: how does gain scale with N and data size? Is there an ordering better than
   alphabetical (semantic clusters, morphological stems)? (EXP-0005 running; `dict:rev` added.)
4. Is there any transform that helps a cmix-class model? Needs a cmix/paq8 build (blocked locally
   by permission policy — ask the user).

### Prioritised queue (expected value / cost)
1. EXP-0003/4/5 results → choose best pipeline for hcm.
2. EXP-0006: enwik8 confirmation of none / best single transforms / best combo with `cm:24:14`.
3. hcm upgrades with ablation: bit-history states + StateMaps; 2-layer mixer; word trigram /
   word-position contexts; SSE on order-2. Each measured on enwik6 → enwik7.
4. Number modelling (digits: 3.2 bpb) — numeric context (digit position within number, previous
   number) as a CM feature.
5. Punctuation modelling (3.7 bpb) — sentence-structure contexts (words since last comma/period).
6. Article-level reordering experiment on enwik8 (starlit idea) — measure with hcm.
7. Study fx2-cmix-transformer / cmix-neif sources and plan how to test transferable ideas there.
