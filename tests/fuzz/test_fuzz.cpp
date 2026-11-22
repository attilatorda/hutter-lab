// Robustness: corrupted / truncated streams must never crash or hang. Decoders either throw
// (FormatError or another std::exception) or return some output; codec decoding of corrupted data
// is additionally caught by the container CRC.
// SPDX-License-Identifier: MIT
#include <random>

#include "../testlib.hpp"
#include "compressors/codec.hpp"
#include "transforms/transform.hpp"

using namespace hlab;

namespace {
Bytes sample_text() {
    std::string s;
    for (int i = 0; i < 40; ++i) s += "The NASA report, filed Mon. The END. ok, x.\n  <tag>A, b; C! ";
    return Bytes(s.begin(), s.end());
}

template <class F>
int fuzz(const Bytes& valid, std::mt19937_64& rng, int iters, F decode) {
    int threw = 0;
    for (int it = 0; it < iters; ++it) {
        Bytes m = valid;
        const int mode = int(rng() % 3);
        if (mode == 0 && !m.empty()) {
            m.resize(size_t(rng() % m.size()));  // truncation
        } else {
            const int flips = 1 + int(rng() % 4);
            for (int f = 0; f < flips && !m.empty(); ++f) m[rng() % m.size()] ^= uint8_t(1 + rng() % 255);
        }
        try {
            (void)decode(m);
        } catch (const std::exception&) {
            ++threw;
        }
    }
    return threw;
}
}  // namespace

TEST(fuzz_transform_streams) {
    std::mt19937_64 rng(31337);
    const Bytes x = sample_text();
    for (const char* spec : {"case:char", "case:dbl", "case:word", "case:span", "case:pred:2", "punct:pair:,;",
                             "punct:exc:,", "punct:side:,.", "sent:fold:.!", "sent:x:.", "dict:freq:50", "space:nl:4",
                             "sent:fold:.+case:word+punct:pair:,"}) {
        const Bytes enc = pipeline_encode(spec, x);
        fuzz(enc, rng, 400, [](const Bytes& m) { return pipeline_decode(m); });
    }
}

TEST(fuzz_codec_streams) {
    std::mt19937_64 rng(2718);
    const Bytes x = sample_text();
    for (const char* codec : {"store", "huff0", "ac0", "ac1", "cm:16"}) {
        const Bytes enc = codec_compress(codec, x);
        const int iters = std::string(codec) == "cm:16" ? 40 : 300;
        const int threw = fuzz(enc, rng, iters, [](const Bytes& m) { return codec_decompress(m); });
        // Nearly every corruption must be detected (CRC-32 + format checks).
        CHECK_MSG(threw >= iters * 95 / 100, std::string(codec) + " detected " + std::to_string(threw));
    }
}
