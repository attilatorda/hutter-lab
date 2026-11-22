# Datasets (not committed)

Populate with `python scripts/download/fetch_datasets.py enwik8 canterbury enwik9` and
`python scripts/download/fetch_datasets.py --derive`. See the script for URLs and official checksums.

| name | path | role |
|---|---|---|
| enwik5/6/7 | derived/enwikN (first 10^N bytes of enwik8) | fast Hutter-specific experiments |
| enwik8 | enwik8/enwik8 | Hutter-specific confirmation |
| enwik9 | enwik9/enwik9 | final target |
| Canterbury | canterbury/* | generalisation (prose, poetry, HTML, C, troff, spreadsheet) |
| json | derived/enwik7-meta.json | generalisation (JSON rendering of enwik7 page metadata) |
| random1m | derived/random1m | incompressible control (seeded PRNG, created by the runner) |
| artificial | derived/artificial | small artificial strings (created by the runner) |
