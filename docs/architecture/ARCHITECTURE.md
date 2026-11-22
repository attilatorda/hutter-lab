# Architecture

## Data flow

```
                     ┌──────────────── hlab encode / bench ────────────────┐
 input bytes ──►  stage 1 ──► stage 2 ──► … ──► stage n  ──►  codec  ──►  archive
 (any bytes)     (case:…)    (punct:…)          (dict:…)     (cm, ac2, huff0 …)
                     │            │                  │            │
                 header+tokens header+tokens   header+dict   container: magic, codec id,
                  in-stream      in-stream       in-stream    size, CRC-32, payload

 archive ──► codec⁻¹ ──► stage n⁻¹ ──► … ──► stage 1⁻¹ ──► original bytes   (verified byte-for-byte)
```

Every stage and codec is **self-describing**: decoding needs no spec, only the stream. All learned
side information (token byte values, capital-expected contexts, dictionaries, indentation depths)
is stored inside the stream, so measured sizes include it.

## Modules (`src/`)

| directory | contents | may the final compressor depend on it? |
|---|---|---|
| `core/` | byte buffers, bounds-checked `Reader`, varints, CRC-32, bit I/O, timing, peak memory | yes |
| `transforms/` | stage interface, pipeline container, `TokenSet`, case/punct/sent/dict/space stages | yes |
| `entropy/` | canonical Huffman, binary arithmetic coder | yes |
| `models/` | counters, stretch/squash, mixer, APM | yes |
| `compressors/` | codec container; order-k AC; `hcm` context mixing | yes |
| `tools/` | `hlab` CLI driver (experiment tool, not a submission) | no |

Experimental Python (`scripts/`) never becomes a dependency of a compressor.

## Stream formats

**Pipeline:** `'H' 'T' 0x01 <n-stages>` followed by stage n's output, whose payload is stage n−1's
output, etc. Each stage output: `<stage-id> <version> <params…> <TokenSet> <payload>`.

| id | stage | params |
|---|---|---|
| 0x01 | `case:{char,dbl,word,span,pred[:k]}` | mode; pred: k, context list |
| 0x02 | `punct:{pair,exc,side}:<set>` | mode, set bytes; side: main length + bitmap |
| 0x03 | `sent:{fold,x}:<terminators>` | mode, terminators |
| 0x04 | `dict:{freq,alpha}:<N>` | mode, word count, '\n'-separated word list |
| 0x05 | `space:nl:<m>` | indentation depths |

**TokenSet:** `<flags> <k token bytes> [<escape byte>]`. Tokens are the least frequent byte values
of the stage's input, never letters or digits; if any has non-zero frequency an escape byte is
added and literal occurrences of reserved bytes are written as `ESC byte`.

**Codec container:** `'H' 'C' 0x01 <codec-id> <varint n> <u32 CRC-32> <payload>`.

## Error handling
`Reader` throws `FormatError` on any out-of-bounds read; decoders validate token sets, markers,
dictionary indices and declared sizes; codecs verify CRC-32. The fuzz tests assert that ≥95% of
random corruptions are detected and that none crash.

## Memory model
Current implementation is in-memory (whole input + output buffers). For enwik8 this is ~200 MB plus
model tables; for enwik9 ~2 GB plus model tables, within the 10 GB limit. Streaming interfaces are
deferred until a candidate needs them (documented trade-off: simpler code, exact reproducibility,
easy byte-for-byte verification).

## Experiment flow
```
experiments/**/EXP-xxxx.json ──► scripts/benchmark/hlab_bench.py ──► results/experiments/registry.jsonl
                                     (hlab bench / external tools,            │
                                      SHA-256 round-trip check)               ▼
                                                              scripts/analysis/report.py ──► tables, charts
```
Records are keyed by (experiment, dataset, transform, codec, hlab binary hash) so results from
different code versions are never mixed.
