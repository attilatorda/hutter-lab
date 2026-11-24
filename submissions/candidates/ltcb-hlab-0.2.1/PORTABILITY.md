# Portability problem in hlab 0.2: archives do not decode across platforms

_Found 2026-11-23, before submission, in hlab 0.2. **Fixed in hlab 0.2.1** (this package): the patch
below is applied in `src/models/cm_parts.hpp`, and the test was repeated on 2026-11-24 with the 0.2.1
source (results at the end)._

## What happens

An archive made by the Windows build doesn't decompress with a Linux build of the same source,
and vice versa. Each platform round-trips its own archives correctly.

Test: enwik7 (10 MB), the LTCB pipeline `case:word+space:nl:8+dict:alpha:12000`, codec `cm:22:31`.
Tables were 2^22 instead of 2^26 because the Linux test machine (Docker) had only 2 GB of memory;
the table size doesn't change the arithmetic involved.

| | Windows: MinGW-w64 g++ 13.2, UCRT | Linux: g++ 13.5, glibc 2.36 (Docker `gcc:13`) |
|---|---|---|
| archive size | 2,117,375 | 2,117,374 |
| archives identical? | no: they differ from byte 1,975 on | |
| decompress own archive | OK | OK |
| decompress the other platform's archive | — | **fails: "format error: CRC mismatch after decompression"** |

The Linux build used the same flags as `CMakeLists.txt` (`-O2 -std=c++20`, no `-march=native`).

## Cause

`squashf` in `src/models/cm_parts.hpp` calls `std::exp`. The C libraries round `expf` differently in
the last bit: on 400,001 test inputs, the fingerprint of the expf results differs between the two
platforms. The mixer computes its weight update from the *unrounded* float `pr_`. So a one-ulp
difference changes the weights slightly even when the 16-bit probability given to the coder is the
same, and the platforms drift apart until a coded bit differs.

The stretch table (built with `std::log`) and the rounded `squash16` values came out identical on
both platforms in this test, but `std::log` differs too, so it is fixed as well.

## Risk for the LTCB entry

Matt Mahoney may build the decompressor from the source zip on a non-Windows machine, or on Windows
with another compiler or C library. If he does, decompressing `enwik9-hlab-0.2.hl` (made on
Windows) will fail the CRC check. It won't silently give wrong output, but the entry can't be
verified.

## Fix: `portable-math.patch`, applied in 0.2.1

The patch replaces `std::exp` and `std::log` with versions built only from IEEE basic operations
(`+ - * /`), plus `floor`, `ldexp` and `frexp`. All of these are exactly specified, so every conforming
platform gives bit-identical results. It assumes no fused multiply-add contraction, which holds for
the current build: ISO `-std=c++20` (GCC then uses `-ffp-contract=off`) and baseline x86-64 has no FMA.

With the patch, on the same test:

| | Windows | Linux |
|---|---|---|
| archive size | 2,117,375 | 2,117,375 |
| archives identical? | **yes** | |
| Linux decompresses the Windows archive | **yes** | |
| pack time | 32 s (unpatched: 38 s) | |

## Options

1. **Submit as is, but specify the platform.** State in the email that the decompressor must be
   built with MinGW-w64 g++ 13.2 on Windows x64, or attach the Windows executable. Many LTCB entries
   are Windows executables. No reruns are needed, but the result is tied to one toolchain.
2. **Apply the patch and rerun.** Rebuild, then pack and unpack enwik9 (about 2 hours) and enwik8
   (about 15 minutes) for new verified sizes. Remake `hlab-0.2-src.zip`, so its size changes by a
   few hundred bytes, and update `SUBMISSION_EMAIL.md`. Sizes should change by at most a few bytes
   (enwik7 is identical). Best done as version 0.2.1, together with the out-of-date help text noted
   in TODO.md.

Option 2 gives an entry anyone can verify on any platform.

Reproduce the test:
```sh
# Windows (MinGW): pack with the current build
./build/hlab pack "case:word+space:nl:8+dict:alpha:12000" cm:22:31 benchmarks/datasets/derived/enwik7 enwik7.win.hl
# Linux (e.g. docker run -it gcc:13): build from the same src/ with -O2 -std=c++20, then
./hlab unpack enwik7.win.hl out && cmp out enwik7      # fails without the patch, passes with it
```

## Re-test with hlab 0.2.1 (2026-11-24)

Same test, enwik7 with `case:word+space:nl:8+dict:alpha:12000` and `cm:22:31`; the Linux build ran
in Docker `gcc:13` (g++ 13.5) from the 0.2.1 source, built with `-O2 -std=c++20`:

| | Windows (MinGW-w64 g++ 13.2) | Linux (g++ 13.5) |
|---|---|---|
| archive size | 2,117,375 | 2,117,375 |
| archives identical? | **yes** (byte for byte) | |
| Linux decompresses the Windows archive | **yes** (`cmp` with enwik7) | |

Option 2 above was taken: 0.2.1 has new verified enwik8 and enwik9 results (see the JSON files and
`SUBMISSION_EMAIL.md` in this folder).
