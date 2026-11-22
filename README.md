# hutter-lab

A research laboratory for lossless text compression, aimed at the
[Hutter Prize](http://prize.hutter1.net/) (compress the 1 GB Wikipedia extract `enwik9`).

The project treats every algorithm as a hypothesis and every benchmark as evidence: ideas are
implemented as small reversible components, tested for exact round trips, measured against several
coders on several datasets, and documented whether they win or lose.

> **Status (2026-11-22):** research infrastructure, first transform/coder experiments and a
> context-mixing baseline. **No Hutter Prize candidate exists.** The official record is
> 100,424,672 bytes (fx2-cmix-T, 2026) and pending entries reach ~93.4 MB; see
> [docs/hutter-prize/RULES_AND_RECORD.md](docs/hutter-prize/RULES_AND_RECORD.md) and
> [docs/research/STRATEGY.md](docs/research/STRATEGY.md).

## Where to read

| file | what |
|---|---|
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
./build/hlab compress cm:22:14 in.txt out.hc
./build/hlab decompress out.hc back.txt

# verified in-memory round trip with sizes, times and peak memory (JSON)
./build/hlab bench "case:word" cm:22 benchmarks/datasets/derived/enwik7

# dataset statistics (entropies, capitalisation and punctuation counts)
./build/hlab stats benchmarks/datasets/derived/enwik7
```

Transform stages: `case:{char,dbl,word,span,pred[:k]}`, `punct:{pair,exc,side}:<chars>`,
`sent:{fold,x}:<terminators>`, `dict:{freq,alpha}:<N>`, `space:nl:<m>`.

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
