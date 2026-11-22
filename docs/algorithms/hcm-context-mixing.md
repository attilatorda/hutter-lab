# hcm — context-mixing compressor (codec `cm[:bits[:flags]]`)

Source: `src/compressors/cm.cpp`, `src/models/cm_parts.hpp`, `src/entropy/arith.hpp`.

## Purpose
1. A *strong* downstream model to test whether transforms survive good modelling.
2. A platform for Track C ablations (each feature is a flag stored in the stream).

## Pipeline per bit
```
 bit history ──► contexts ──► counters (p_i) ──► stretch ──► mixer(s) ──► APM(c0), APM(c0,c1) ──► arithmetic coder
                    │                                ▲
                 match model ────────────────────────┘
```
1. **Contexts** (recomputed at byte boundaries): order-0 and order-1 in direct tables; order 2, 3,
   4, 6, current word (case-folded letters, or previous byte between words), word bigram in hashed
   tables. Optional: FOLD (case-folded order 3, 5), SPARSE (bytes 2–3; bytes 1 and 3), TEXT
   (wiki state × first byte of line × previous byte; wiki state × order 3); CAPS (case-folded word
   × capitalisation state of current and previous word).
2. **Hashed tables**: 2^bits 32-bit slots, grouped in 16-slot buckets (one 64-byte cache line);
   a bucket serves one context *and nibble*: slot 0 holds an 8-bit checksum, slots 1–15 the 15
   nodes of the binary tree of a nibble. Lookup at bit 0 and bit 4 only; 2-way associative; on a
   miss the less-used bucket (smaller count in slot 1) is replaced.
3. **Counter**: 22-bit probability + 10-bit count; update p += (y − p)/(n + 1.5), n capped at 1023
   (orders 0–1) or 255 (hashed). Fast learning for new contexts, stable estimates for old ones.
   With **HIST** (flag 16) hashed slots instead hold a 16-bit probability, a 6-bit count and the
   last ≤ 9 bits seen in that slot (with a sentinel); a per-model 1024-entry adaptive map turns the
   bit history into a second mixer input — a cheap stand-in for PAQ's bit-history state machines.
4. **Match model**: hash of the last 6 bytes → last position; verified backwards (up to 400 bytes);
   while the predicted byte agrees with the bits so far, input = stretch(StateMap[min(len) bucket,
   expected bit]); otherwise 0.
5. **Mixer**: p = σ(Σ w_i·stretch(p_i)), weights selected by partial byte c0 × match state (768
   sets), learning rate 0.02. MIX2 adds a second mixer selected by the previous byte; the two
   outputs are averaged in the logit domain.
6. **SSE**: two APMs with 33 interpolation buckets (contexts c0 and c0·c1), rate 1/128;
   final p = (p_mix + p_apm1 + 2·p_apm2)/4.
7. **Coder**: 32-bit carry-less binary arithmetic coder, probabilities clamped to [32, 65504]/65536.

## Measured (enwik6, 1,000,000 bytes; bits = 22)
| flags | features | bytes | vs flags 0 |
|---:|---|---:|---:|
| 0 | base (≈ v1) | 240,448 | — |
| 1 | FOLD | 241,055 | +0.25% |
| 2 | SPARSE | 240,626 | +0.07% |
| 4 | TEXT | 237,007 | −1.43% |
| 8 | MIX2 | 235,785 | −1.94% |
| 12 | TEXT+MIX2 | 231,662 | −3.65% |
| 13 | FOLD+TEXT+MIX2 | 231,633 | −3.67% |
| 14 | SPARSE+TEXT+MIX2 | **231,215** | **−3.84%** |
| 15 | FOLD+SPARSE+TEXT+MIX2 | 231,248 | −3.83% |
| 16 | HIST | 237,390 | −1.27% |
| 31 | 15 + HIST | **229,351** | **−4.62%** |
| 32 | CAPS | 240,458 | +0.00% |
| 63 | 31 + CAPS | 229,573 | −4.52% |

SPARSE only pays off when a second mixer can weight it per context (interaction); FOLD does not
pay off at all (the word model is already case-insensitive).

## Speed and memory
~1.7–2 µs/byte with flags 0, ~3.5 µs/byte with flags 14 on a Ryzen 5 2600X; memory ≈ (number of
hashed contexts) × 4·2^bits bytes + 16 MB match table + input/output buffers.

## Known weaknesses (next steps)
* HIST is a simplified bit history; full PAQ nonstationary state machines may gain more.
* No indirect contexts, no word-position/column contexts, no 2-layer mixer network.
* Checksums are only 8 bits; at enwik8 scale collisions grow — use bits ≥ 24.
