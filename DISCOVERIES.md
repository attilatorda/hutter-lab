# Discoveries

Findings that held up under measurement. Each links to its evidence. "Discovery" means *new to
this project*, not necessarily new to the field — see PRIOR_ART.md before treating anything as novel.

## D1. Capitalisation markers help LZ coders but hurt context models (EXP-0002)
On enwik7, every marker grammar improves gzip (−0.56…−0.78%) and xz (−0.28…−0.61%) but worsens
order-2 arithmetic coding (+1.3…+1.5%) and hcm context mixing (+0.19…+0.61%). Mechanism: LZ gains
longer exact matches when "The"/"the" become identical; fixed-order models lose a byte of context
per marker; a CM with a case-insensitive word model gains almost nothing from merged statistics.

## D2. The benefit of case folding for CM shrinks with data size (EXP-0002)
`case:word` under hcm: alice29 (152 KB) −0.35%, lcet10 (427 KB) +0.10%, enwik7 (10 MB) +0.19%.
Statistics sharing matters when data is scarce; with enough data the model learns both forms and
only pays for the markers. Prediction to test: worse still on enwik8.

## D3. Implicit (learned) capitalisation is best for order-0, worst for CM (EXP-0002)
`case:pred:3` stores ~2 KB of capital-expected contexts and makes order-0 Huffman *gain* (−0.53%)
where explicit markers lose (+0.50%), but it is the worst case variant for hcm (+0.61%), and hcm gets
worse the more contexts are made implicit (k = 1, 2, 3 → +0.37, +0.45, +0.61%).

## D4. Folding near-certain punctuation helps only coders without fractional bits (EXP-0002)
`, ` / `. ` folding: huff0/ac0 −0.2…−0.5%; hcm +0.1…+0.2%. Under hcm the space after a comma costs
~0.1 bit; removing it saves nothing and costs a context byte.

## D5. Separate exception streams are the worst exception mechanism (EXP-0002)
For the same comma information, `punct:side` (bitmap appended to the stream) is worse than inline
exceptions for every context coder (e.g. lcet10 hcm +0.45% vs +0.18% for `exc`; alice29 bzip2
+1.65%). Separating a decision from its context destroys the predictability of the decision.

## D6. Dictionary code *ordering* decides whether a dictionary helps CM (EXP-0002)
Identical 4096-word dictionary, identical transformed size: frequency-ordered codes +0.22%,
alphabetically ordered codes −0.46% under hcm on enwik7. The prefix token becomes an informative
context ("word starts with c–d") only when codes are ordered by spelling. Consistent with paq8hp's
use of a similarity-ordered dictionary (prior art). EXP-0007: suffix-ordered codes (`dict:rev`) gain
only −0.37% vs −0.79% for prefix-ordered under hcm(15) — the first letters are what the code byte
should carry.

## D7. Whitespace-run folding is the one formatting transform that helps every coder (EXP-0002)
`space:nl:8` (newline + XML indentation → one token): −0.06…−0.35% for all seven coders on enwik7.
Removes long fully-determined runs, not a single near-certain byte.

## D8. Where the bits go in enwik (cost attribution, hcm flags 14, enwik7)
Prose letters: 55.7% of input → **63.8% of output** (2.02 bpb). Punctuation 3.70 bpb and digits
3.22 bpb are the most expensive per byte. XML page metadata is 5.0% of input but only **1.8% of
output** (0.64 bpb). Spaces cost 0.66 bpb. → The compression frontier is language modelling of
words; structural metadata tricks have a small ceiling on this part of the data.
(`results/benchmark-history/enwik7-cost-attribution-cm22-14.json`)

## D9. CM ablation: structure contexts and a second mixer pay; case folding inside CM does not (enwik6)
hcm features on enwik6: TEXT (wiki state contexts) −1.43%, MIX2 (second mixer by previous byte)
−1.94%, SPARSE alone +0.07% but −0.18% on top of TEXT+MIX2, FOLD (case-folded contexts) +0.25%.
Best: flags 14 = 231,215 bytes (−3.84%). Being confirmed on more data in EXP-0004.

## D10. Adaptive order-0 coding beats the static order-0 entropy bound (EXP-0001)
enwik7: ac0 6,270,190 bytes < H0 bound 6,374,151 bytes < huff0 6,413,242 bytes. "Entropy" is a
property of a model; adaptivity exploits non-stationarity a static histogram cannot see.

## D11. Transforms that are harmful alone can be essential in combination (EXP-0003, EXP-0006)
`case:word` hurts hcm alone (+0.16% enwik7, +0.30% enwik8) but placed *before* a word dictionary it
adds a large extra gain: interaction −16,232 B (enwik7) and −133,230 B (enwik8) beyond the sum of the
individual effects. Folding case merges "The"/"the" into one dictionary entry. Reversed order
(dict → case) loses the synergy. Pipeline *order* is a first-class design variable.

## D12. The useful dictionary size grows with data size (EXP-0005, EXP-0006)
For hcm: best N ≈ 1–4K words on enwik7 (10 MB) but 12K > 4K on enwik8 (100 MB); dictionary gain
−0.70% (enwik7, 4K) → −1.97% (enwik8, 4K); on ≤ 1 MB files dictionaries lose (header cost).
For enwik9 a still larger dictionary — embedded in the decompressor, counted once — is indicated
(consistent with what record holders do).

## D13. All enwik7 conclusions held on enwik8, with larger magnitudes (EXP-0006)
Best enwik8 pipeline for every coder: `case:word+space:nl:8+dict:alpha:12000`
(hcm cm:24:15 19,981,964 B = −2.97%; xz −5.27%; gzip −11.53%; ac2 −25.91%).

## D14. A cheap bit-history feature recovers part of PAQ's state-machine advantage (enwik6)
Storing the last ≤ 9 bits per context slot and mapping them through a per-model adaptive table
(hcm flag 16) gains −1.27% alone and −0.82% on top of all other features (229,351 B on enwik6).
