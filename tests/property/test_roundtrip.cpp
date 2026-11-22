// Property tests: decode(encode(x)) == x for every stage, random pipelines and every codec,
// over adversarial generated inputs (random bytes, text-like strings saturated with markers,
// all byte values, and hand-picked edge cases).
// SPDX-License-Identifier: MIT
#include <random>
#include <string>

#include "../testlib.hpp"
#include "compressors/codec.hpp"
#include "transforms/transform.hpp"

using namespace hlab;

namespace {

const std::vector<std::string> kStages = {
    "case:char", "case:dbl", "case:word", "case:span", "case:pred:1", "case:pred:2", "case:pred:3",
    "punct:pair:,", "punct:pair:,.;:?!", "punct:exc:,", "punct:exc:,;", "punct:side:,", "punct:side:,.",
    "sent:fold:.", "sent:fold:.?!", "sent:x:.", "sent:x:.?!", "dict:freq:300", "dict:alpha:600",
    "space:nl:8", "space:nl:1", "dict:rev:700",
};

Bytes B(const std::string& s) { return Bytes(s.begin(), s.end()); }

Bytes random_bytes(std::mt19937_64& rng, size_t n) {
    Bytes b(n);
    for (auto& x : b) x = uint8_t(rng());
    return b;
}

// Text-like generator: words in random case patterns, punctuation with/without spaces, newlines with
// indentation, and occasional low control bytes (which collide with preferred token values).
Bytes texty(std::mt19937_64& rng, size_t n) {
    static const char* words[] = {"the", "The", "THE", "NASA", "nAsA", "iPhone", "a", "A", "I", "of", "McDonald",
                                  "x", "Hello", "WORLD", "e", "g", "Mr", "USA", "HTML", "ok"};
    static const char* seps[] = {" ", ", ", ",", ". ", ".", "? ", "! ", "; ", ": ", "\n", "\n  ", "\n    ", "  ",
                                 "3.14", " (", ") ", "'''", "[[", "]]", "&quot;", "\t", "...", ". . "};
    Bytes b;
    while (b.size() < n) {
        const auto r = rng() % 100;
        if (r < 55) {
            const char* w = words[rng() % (sizeof words / sizeof *words)];
            b.insert(b.end(), w, w + std::char_traits<char>::length(w));
        } else if (r < 95) {
            const char* s = seps[rng() % (sizeof seps / sizeof *seps)];
            b.insert(b.end(), s, s + std::char_traits<char>::length(s));
        } else {
            b.push_back(uint8_t(rng() % 40));  // control bytes incl. 0x00..0x27
        }
    }
    b.resize(n);
    return b;
}

std::vector<Bytes> edge_cases() {
    std::vector<Bytes> v = {B(""), B("A"), B("a"), B(","), B(", "), B("."), B(". "), B(". A"), B(". a"),
                            B("NASA"), B("A B C"), B("AB CD EF"), B("AB, CD"), B("\n"), B("\n "), B("  "),
                            B("ABC."), B("x. Y. Z"), B("THE END. NEXT"), Bytes(1000, 'A'), Bytes(1000, ' '),
                            Bytes(1000, 0x01), Bytes(1000, 0x00), B(",,,,,  ,, ,"), B("?!.,;:"), B("aB"), B("Ab"),
                            B("\xC3\x89t\xC3\xA9 \xE2\x82\xAC"), B("\xFF\xFE\x80\xC0invalid utf8 \xED\xA0\x80")};
    Bytes all;
    for (int i = 0; i < 256; ++i) all.push_back(uint8_t(i));
    v.push_back(all);
    Bytes all2 = all;
    for (int i = 0; i < 256; ++i) all2.push_back(uint8_t(255 - i));
    v.push_back(all2);
    std::string longword(70000, 'q');
    v.push_back(B("Start " + longword + " END"));
    return v;
}

void check_stage(const std::string& spec, const Bytes& x) {
    const Bytes enc = make_stage(spec)->encode(x);
    const Bytes dec = decode_stage(enc);
    CHECK_MSG(dec == x, "stage " + spec + " failed on input of size " + std::to_string(x.size()));
}

}  // namespace

TEST(property_stage_roundtrip_edge_cases) {
    for (const auto& s : kStages)
        for (const auto& x : edge_cases()) check_stage(s, x);
}

TEST(property_stage_roundtrip_random) {
    std::mt19937_64 rng(12345);
    for (int trial = 0; trial < 60; ++trial) {
        const size_t n = size_t(rng() % 4000);
        const Bytes x = (trial % 3 == 0) ? random_bytes(rng, n) : texty(rng, n);
        for (const auto& s : kStages) check_stage(s, x);
    }
}

TEST(property_random_pipelines) {
    std::mt19937_64 rng(999);
    for (int trial = 0; trial < 300; ++trial) {
        const int k = 1 + int(rng() % 4);
        std::string spec;
        for (int i = 0; i < k; ++i) {
            if (i) spec += "+";
            spec += kStages[rng() % kStages.size()];
        }
        const Bytes x = (trial % 4 == 0) ? random_bytes(rng, rng() % 3000) : texty(rng, rng() % 3000);
        const Bytes enc = pipeline_encode(spec, x);
        CHECK_MSG(pipeline_decode(enc) == x, "pipeline " + spec);
    }
}

TEST(property_codec_roundtrip) {
    std::mt19937_64 rng(4242);
    std::vector<Bytes> inputs = edge_cases();
    for (int t = 0; t < 8; ++t) inputs.push_back(t % 2 ? texty(rng, rng() % 20000) : random_bytes(rng, rng() % 20000));
    for (const char* codec : {"store", "huff0", "ac0", "ac1", "ac2", "cm:18", "cm:18:15", "cm:18:6", "cm:18:31", "cm:18:16"})
        for (const auto& x : inputs) {
            const Bytes c = codec_compress(codec, x);
            CHECK_MSG(codec_decompress(c) == x, std::string("codec ") + codec);
        }
}

TEST(property_pipeline_plus_codec) {
    std::mt19937_64 rng(77);
    const Bytes x = texty(rng, 50000);
    for (const char* spec : {"sent:fold:.+case:word+punct:pair:,", "case:pred:2+dict:alpha:500", "case:dbl+punct:side:,.;"})
        for (const char* codec : {"huff0", "ac1", "cm:18"}) {
            const Bytes t = pipeline_encode(spec, x);
            const Bytes c = codec_compress(codec, t);
            CHECK(pipeline_decode(codec_decompress(c)) == x);
        }
}
