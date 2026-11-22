# Stateful text transforms: capitalisation, punctuation, sentences, whitespace, dictionary

Sources: `src/transforms/*.cpp`. Formats are pinned by regression tests in
`tests/unit/test_transforms.cpp`. Results: see EXPERIMENT_LOG.md (EXP-0002, EXP-0003).

## Common machinery
* **Token allocation** (`tokens.hpp`): each stage reserves the k least-frequent byte values of *its
  own input* (never letters/digits, never bytes the stage reinterprets). If any reserved value
  occurs in the input, one more value becomes an ESCAPE and literal occurrences are written as
  `ESC byte`. enwik has ≥ 40 unused byte values, so no escapes occur there.
* **Word** = maximal run of ASCII letters. Bytes ≥ 0x80 are opaque (UTF-8 is never altered).
* **Self-describing header** per stage; learned data (contexts, dictionaries, depths) in-stream.

## 1. Capitalisation (`case:`)

| mode | grammar | tokens | example: `The NASA iPhone` |
|---|---|---|---|
| `char` | each capital X → UP x | UP | `↑the ↑n↑a↑s↑a i↑phone` |
| `dbl` | all-caps word (len ≥ 2) → UP UP word; else per letter | UP | `↑the ↑↑nasa i↑phone` |
| `word` | all-caps word → ALL word; else per letter | UP, ALL | `↑the ⇑nasa i↑phone` |
| `span` | run of all-caps words → ON words OFF | UP, ON, OFF | `NASA HQ, USA` → `⟨nasa hq, usa⟩` |
| `pred:k` | like `word`, but in learned *capital-expected* contexts an unmarked first letter is uppercase and NOCAP marks lowercase | UP, ALL, NOCAP | `x. The` → `x. the`; `x. the` → `x. ⊘the` |

`dbl` is unambiguous because a per-letter UP is always followed by a letter, never by another UP.

**`pred:k` learning.** The context is the k bytes before the word. For each context the encoder
counts capitalised (non-all-caps) vs lowercase words. A context is selected when
`cap − low > k + 1` (markers saved minus header bytes). The sorted context list is stored in the
header; the decoder applies the same rule using the bytes it has already decoded.
Why it may help: on enwik the most frequent capital-preceding contexts are `[[` (543,812 times in
enwik8), `e `, `. `, `n `… — sentence ends are only the third most common.

**Expected effect by coder.** Order-0 Huffman: marker cost vs smaller alphabet. Order-k models: the
marker displaces one byte of context, so they should *lose*. LZ coders: "The"/"the" become the same
string → longer matches. CM with a case-insensitive word model: little to gain.

## 2. Punctuation + space folding (`punct:`)
| mode | ", " | bare "," | tokens |
|---|---|---|---|
| `pair` | T, | , | one per set byte |
| `exc` | , | EXC , | one |
| `side` | , (space removed) + bit 1 in side stream | , + bit 0 | none |

`pair` and `exc` are relabellings of each other (same information); they differ only in which byte
value the frequent case uses — relevant to bit-level context models. `side` moves the decision to a
separately packed bitmap appended after the main stream.

## 3. Sentence boundaries (`sent:`)
* `fold`: `X␠` + capital L → S_X + lowercase(l); everything else literal (implicit exception).
* `x`: `X␠` always → S_X; a following letter is uppercase by default; NOCAP marks lowercase.
Must precede a case stage in a pipeline. Purely syntactic, so `e.g. The`, `3.14`, `Mr. Smith`
need no linguistic handling — they are encoded exactly whatever the rule "means".

## 4. Newline + indentation (`space:nl:m`)
`\n` followed by a maximal run of exactly k spaces → NL_k for the m most frequent depths
(enwik8: depths 6, 4, 8, 2 for the XML page structure).

## 5. Word dictionary (`dict:{freq,alpha}:N`)
Up to N words with the largest estimated saving `f·(len−2) − (len+1)` are replaced by 2-byte codes
`P_i b` (index i·256+b); the word list is stored in the header. `alpha` orders the selected words
alphabetically (words sharing initial letters share the prefix byte), `freq` by saving.
