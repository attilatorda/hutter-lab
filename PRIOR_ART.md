# Prior art

What already exists for each idea this project investigates. Nothing here is claimed as novel
unless a proper prior-art search says so; entries marked "search incomplete" were checked only
against the sources listed.

## Capitalisation transforms (`case:*`)
* **Capital conversion / flags** — WRT and XWRT (Skibiński, Grabowski, Deorowicz, 2005–2007):
  a flag symbol before a word whose first letter is uppercase, another for all-uppercase words,
  with the word itself lowercased. Equivalent to our `case:word`.
* **paq8hp / phda9 / cmix preprocessing** (Rhatushnyak; Knoll): enwik-specific transforms include
  capital-letter escapes before dictionary coding. The phda9 transforms are open source
  ("readalike_prepr" in starlit).
* **Per-letter escape** (our `case:char`) is the textbook form; the **double-marker** form
  (`case:dbl`, UP UP = all-caps word) is the idea stated in this project's brief. We have not found
  this exact grammar published, but it is a trivial relabelling of WRT's two-flag scheme
  (search incomplete).
* **Caps spans** (`case:span`): XWRT has an all-caps flag per word; multi-word spans with
  open/close markers are a natural variant (search incomplete).
* **Context-predicted capitalisation with inverted markers** (`case:pred`): implicit capitalisation
  after sentence ends exists in several text preprocessors (e.g. "capital after period" rules
  in WRT-family experiments and in Abel & Teahan's universal text preprocessing). Learning the set
  of capital-expected contexts from the data and storing it in the header: no publication found in
  our limited search (search incomplete; not claimed novel).

## Punctuation folding (`punct:*`, `sent:*`)
* Abel & Teahan (2005), "Universal text preprocessing for data compression": replacing frequent
  character pairs/digrams and punctuation handling as preprocessing.
* Digram/byte-pair encoding (Gage 1994, "A New Algorithm for Data Compression", BPE) — folding the
  most frequent pairs into new symbols, applied recursively. `punct:pair` is BPE restricted to
  hand-chosen pairs.
* Side-stream exceptions (`punct:side`) are a standard "separate streams" technique (e.g. XMill
  containers; LZ77 flag streams).

## Dictionary substitution (`dict:*`)
* WRT/XWRT; paq8hp's built-in English dictionary (~44K words) whose ordering groups related words;
  cmix `english.dic`; phda9; Brotli's static dictionary.

## Newline/indentation folding (`space:nl`)
* XML-aware preprocessors (XMill, XWRT's XML mode) tokenise tags and whitespace.

## Context mixing (`hcm`)
* Architecture follows lpaq1 (Mahoney 2007, GPL): orders 1–6, word model, match model, single
  mixer selected by partial byte, two APMs, nibble-bucketed hash tables. `hcm` is an independent
  implementation (MIT) using direct adaptive-rate counters instead of bit-history states.

## Hutter-prize-specific ideas (to study)
* Article reordering by similarity — starlit (Margaritov 2021), refined in fx2-cmix, cmix-lex.
* Offline-pretrained transformer embedded in the decompressor — fx2-cmix-transformer (Ivanov 2026).
* Semantic cache over transformer states, census-template splitting, a/an and title-repetition
  rules — cmix-neif (Wölk 2026).
