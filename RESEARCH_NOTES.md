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

### Open questions (as of session start; see "Answered questions")
1. Why does `case:pred` hurt CM more than explicit markers? Test: give hcm a context feature
   "current word started with a capital" on raw text and see if it gains (would show capitals carry
   word-class information).
2. Does D2 (case folding helps CM only on small data) hold on enwik8? (EXP-0006 queued.)
3. Dictionary: how does gain scale with N and data size? Is there an ordering better than
   alphabetical (semantic clusters, morphological stems)? (EXP-0005 running; `dict:rev` added.)
4. Is there any transform that helps a cmix-class model? Needs a cmix/paq8 build (blocked locally
   by permission policy — ask the user).

### Milestone status (end of session 1)
| milestone | status |
|---|---|
| M0 repo + environment | done |
| M1 knowledge base | done (docs/fundamentals, PRIOR_ART, Hutter research) |
| M2 baselines + benchmark framework | done (EXP-0001; external tools gzip/bzip2/xz/brotli; no paq/cmix locally — see F7) |
| M3 reversible transform framework | done (5 stage families, token allocator, pipeline container) |
| M4 original text ideas, individually | done (EXP-0002) |
| M5 Huffman / arithmetic / range coding | done (Huffman, binary AC; rANS documented, not implemented — no size benefit) |
| M6 dictionaries / tokenisation | started (EXP-0005, EXP-0007) |
| M7 statistical modelling | started (hcm + ablations EXP-0004, HIST, CAPS) |
| M8 pairwise combinations | done for the current transform set (EXP-0003, interaction analysis) |
| M9 hybrids | first confirmation on enwik8 (EXP-0006) |
| M10–M12 | not started |

### Answered questions
* Q2 answered (EXP-0006): yes — case folding alone hurts hcm more on enwik8 (+0.30%).
* Q3 partly answered (EXP-0005/0007): gain peaks at small N on 10 MB, larger N on 100 MB;
  alphabetical (prefix) ordering beats suffix and frequency ordering.
* Q1: CAPS context gave nothing (F8); the "merging after proper nouns" explanation is untested.

### Prioritised queue (expected value / cost)
1. Confirm HIST on enwik7 and enwik8 (`cm:24:31` with the best pipeline) — expected ≈ −0.8%.
2. Dictionary for enwik9 scale: larger N, embedded/static dictionary counted in the program size,
   orderings that keep the first letter *and* group morphology/semantics.
3. hcm upgrades with ablation: full bit-history state machines; 2-layer mixer; word trigram /
   word-position contexts; SSE on order-2. Each measured on enwik6 → enwik7.
4. Number modelling (digits: 3.2 bpb) — numeric context (digit position within number, previous
   number) as a CM feature.
5. Punctuation modelling (3.7 bpb) — sentence-structure contexts (words since last comma/period).
6. Article-level reordering experiment on enwik8 (starlit idea) — measure with hcm.
7. Study fx2-cmix-transformer / cmix-neif sources and plan how to test transferable ideas there.
