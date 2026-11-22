// Integration: round trips on real files when the datasets are present (skipped otherwise).
// SPDX-License-Identifier: MIT
#include <cstdio>
#include <filesystem>

#include "../testlib.hpp"
#include "compressors/codec.hpp"
#include "transforms/transform.hpp"

using namespace hlab;

#ifndef HLAB_DATA_DIR
#define HLAB_DATA_DIR "benchmarks/datasets"
#endif

TEST(integration_canterbury_and_enwik5) {
    namespace fs = std::filesystem;
    const fs::path root(HLAB_DATA_DIR);
    std::vector<fs::path> files;
    for (const char* f : {"canterbury/alice29.txt", "canterbury/cp.html", "canterbury/fields.c", "canterbury/kennedy.xls",
                          "canterbury/ptt5", "derived/enwik5"})
        if (fs::exists(root / f)) files.push_back(root / f);
    if (files.empty()) {
        std::printf("         (datasets not present; skipped)\n");
        return;
    }
    for (const auto& p : files) {
        const Bytes x = read_file(p.string());
        for (const char* spec : {"case:word", "case:pred:2", "sent:fold:.?!+case:span+punct:pair:,;:+space:nl:8",
                                 "case:dbl+dict:alpha:4000"}) {
            const Bytes t = pipeline_encode(spec, x);
            CHECK_MSG(pipeline_decode(t) == x, p.string() + " " + spec);
        }
        for (const char* codec : {"huff0", "ac2", "cm:20"}) {
            const Bytes c = codec_compress(codec, x);
            CHECK_MSG(codec_decompress(c) == x, p.string() + " " + codec);
        }
    }
}
