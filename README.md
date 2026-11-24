# hutter-lab

A research laboratory for lossless text compression, aimed at the
[Hutter Prize](http://prize.hutter1.net/) (compress the 1 GB Wikipedia extract `enwik9`).

The project treats every algorithm as a hypothesis and every benchmark as evidence: ideas are
implemented as small reversible components, tested for exact round trips, measured against several
coders on several datasets, and documented whether they win or lose.

> **Status (2026-11-22, end of session 1):** research infrastructure, 7 experiments (853
> registered runs plus ~30 tuning runs, all verified), a context-mixing compressor (`hcm`). Large Text Compression Benchmark entry
> prepared: **enwik9 159,622,569 bytes, enwik8 19,135,536 bytes** (`hlab pack
> "case:word+space:nl:8+dict:alpha:12000" cm:26:31`; hlab 0.2.1 since 2026-11-24, whose archives decode
> on any platform; decompressor source zip 38,692 bytes) —
> see [CURRENT_BEST.md](CURRENT_BEST.md). **No Hutter Prize
> candidate exists**: the official record is 100,424,672 bytes for *enwik9* (fx2-cmix-T, 2026) and
> pending entries reach ~93.4 MB — see [docs/hutter-prize/RULES_AND_RECORD.md](docs/hutter-prize/RULES_AND_RECORD.md)
> and [docs/research/STRATEGY.md](docs/research/STRATEGY.md).
>
> Headline findings so far ([DISCOVERIES.md](DISCOVERIES.md)): capitalisation markers and
> punctuation folding help LZ/order-0 coders but *hurt* strong context models on their own; yet
> case folding placed *before* a word dictionary produces a large synergy (−133 KB on enwik8);
> dictionary code ordering (alphabetical vs frequency) decides whether a dictionary helps CM;
> 64% of the compressed size of enwik is the cost of predicting letters of words.

## Where to read

| file | what |
|---|---|
| **[REPORT.md](REPORT.md)** | **complete report: every approach, experiment and result in one place** |
| [CURRENT_BEST.md](CURRENT_BEST.md) | best measured configurations + exact reproduction commands |
| [EXPERIMENT_LOG.md](EXPERIMENT_LOG.md) | every experiment: hypothesis, setup, results, conclusion |
| [DISCOVERIES.md](DISCOVERIES.md) | findings that held up under measurement |
| [FAILED_EXPERIMENTS.md](FAILED_EXPERIMENTS.md) | negative results and why |
| [RESEARCH_NOTES.md](RESEARCH_NOTES.md) | running notes, open questions, next experiments |
| [PRIOR_ART.md](PRIOR_ART.md) | what already exists for each idea |
| [docs/fundamentals/](docs/fundamentals/) | information theory, entropy coding, LZ/dictionaries, CM, transforms |
| [docs/algorithms/](docs/algorithms/) | one document per implemented algorithm |
| [docs/architecture/ARCHITECTURE.md](docs/architecture/ARCHITECTURE.md) | data flow, stream formats, modules |

## Build

Requirements: CMake ≥ 3.20, a C++20 compiler (tested: MinGW-w64 g++ 13.2 on Windows 10), Ninja
(optional), Python ≥ 3.10 (+ matplotlib for charts). No third-party C++ libraries.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/hlab_tests          # unit, property, fuzz, regression and integration tests
```

## Data

```sh
python scripts/download/fetch_datasets.py enwik8 canterbury   # verified against official MD5/SHA-1
python scripts/download/fetch_datasets.py enwik9              # 322 MB download, 1 GB extracted
python scripts/download/fetch_datasets.py --derive            # enwik5/6/7 prefixes, JSON sample
```
Datasets live in `benchmarks/datasets/` and are never committed.

## Use

```sh
# reversible transform pipeline (stages applied left to right; output is self-describing)
./build/hlab encode "sent:fold:.+case:word+punct:pair:," in.txt out.t
./build/hlab decode out.t back.txt

# entropy coding back ends: store huff0 ac0 ac1 ac2 cm[:bits[:flags]]
#   cm flags: 1 fold, 2 sparse, 4 text (wiki structure), 8 mix2, 16 hist (bit history), 32 caps
./build/hlab compress cm:22:14 in.txt out.hc
./build/hlab decompress out.hc back.txt

# verified in-memory round trip with sizes, times and peak memory (JSON)
./build/hlab bench "case:word" cm:22 benchmarks/datasets/derived/enwik7

# dataset statistics (entropies, capitalisation and punctuation counts)
./build/hlab stats benchmarks/datasets/derived/enwik7

# where do the bits go? per-byte model cost, then attribution by content category
./build/hlab costmap 22 14 benchmarks/datasets/derived/enwik7 enwik7.cost
python scripts/analysis/cost_attribution.py benchmarks/datasets/derived/enwik7 enwik7.cost
```

Transform stages: `case:{char,dbl,word,span,pred[:k]}`, `punct:{pair,exc,side}:<chars>`,
`sent:{fold,x}:<terminators>`, `dict:{freq,alpha,rev}:<N>`, `space:nl:<m>`.

## Experiments

```sh
python scripts/benchmark/hlab_bench.py experiments/transformations/EXP-0002-individual-transforms.json
python scripts/analysis/report.py EXP-0002 --chart
```
Each experiment is a JSON file (hypothesis, datasets, transforms, codecs). Every run is verified by
SHA-256 round trip and appended to `results/experiments/registry.jsonl`, keyed by the hash of the
`hlab` binary so results from different code versions never mix.

## Layout

```
src/core          byte buffers, bounds-checked reader, CRC-32, bit I/O
src/transforms    reversible stages + pipeline container + token allocator
src/entropy       canonical Huffman, binary arithmetic coder
src/models        counters, mixer, APM (context-mixing parts)
src/compressors   codec container, order-k coders, hcm context-mixing compressor
src/tools         hlab CLI
tests/            unit, property, fuzz, regression, integration
experiments/      experiment definitions (JSON)
scripts/          download, benchmark runner, analysis
results/          registry of measured runs, reports, charts
docs/             knowledge base, algorithm notes, Hutter Prize research
```

## License

MIT (see [LICENSE](LICENSE)). Third-party compressors used as baselines are invoked as external
programs and are not part of this code base.
