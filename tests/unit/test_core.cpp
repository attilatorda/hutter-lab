// SPDX-License-Identifier: MIT
#include <array>
#include <random>

#include "../testlib.hpp"
#include "core/bitio.hpp"
#include "core/common.hpp"
#include "entropy/huffman.hpp"
#include "transforms/tokens.hpp"

using namespace hlab;

TEST(core_varint_roundtrip) {
    const uint64_t values[] = {0, 1, 127, 128, 255, 300, 16383, 16384, (1ull << 32) - 1, 1ull << 40, ~0ull};
    Bytes b;
    for (auto v : values) put_varint(b, v);
    Reader r(b);
    for (auto v : values) CHECK(r.varint() == v);
    CHECK(r.eof());
}

TEST(core_reader_truncation_throws) {
    Bytes b = {0x80, 0x80};
    Reader r(b);
    CHECK_THROWS(r.varint());
    Reader r2(b);
    CHECK_THROWS(r2.u32le());
    Reader r3(b);
    CHECK_THROWS(r3.take(3));
}

TEST(core_crc32_known_value) {
    const char* s = "123456789";
    CHECK(crc32(reinterpret_cast<const uint8_t*>(s), 9) == 0xCBF43926u);
    CHECK(crc32(nullptr, 0) == 0);
}

TEST(core_bitio_roundtrip) {
    std::mt19937 rng(7);
    std::vector<std::pair<uint32_t, int>> items;
    Bytes b;
    BitWriter w(b);
    for (int i = 0; i < 1000; ++i) {
        const int n = int(rng() % 32) + 1;
        const uint32_t v = rng() & (n == 32 ? 0xffffffffu : ((1u << n) - 1));
        items.emplace_back(v, n);
        w.put(v, n);
    }
    w.flush();
    BitReader r(b.data(), b.data() + b.size());
    for (auto [v, n] : items) CHECK(r.get(n) == v);
}

TEST(huffman_kraft_and_limits) {
    std::mt19937_64 rng(1);
    for (int trial = 0; trial < 200; ++trial) {
        std::array<uint64_t, 256> f{};
        const int used = int(rng() % 256) + 1;
        for (int i = 0; i < used; ++i) f[rng() % 256] = (trial % 3 == 0) ? (uint64_t(1) << (rng() % 40)) : rng() % 1000 + 1;
        const auto len = huffman::code_lengths(f);
        uint64_t kraft = 0;
        int nused = 0;
        for (int s = 0; s < 256; ++s) {
            if (f[size_t(s)]) {
                CHECK(len[size_t(s)] >= 1 && len[size_t(s)] <= huffman::kMaxLen);
                kraft += uint64_t(1) << (huffman::kMaxLen - len[size_t(s)]);
                ++nused;
            } else {
                CHECK(len[size_t(s)] == 0);
            }
        }
        CHECK(kraft <= (uint64_t(1) << huffman::kMaxLen));
        if (nused > 1) CHECK(kraft == (uint64_t(1) << huffman::kMaxLen));  // complete code
    }
}

TEST(huffman_optimal_small_example) {
    // Frequencies 1,1,2,4 (a classic) -> lengths 3,3,2,1, cost 1*3+1*3+2*2+4*1 = 14 bits.
    std::array<uint64_t, 256> f{};
    f['a'] = 1;
    f['b'] = 1;
    f['c'] = 2;
    f['d'] = 4;
    const auto len = huffman::code_lengths(f);
    CHECK(huffman::coded_bits(f, len) == 14);
    const auto codes = huffman::canonical_codes(len);
    // prefix-free check
    for (int x : {'a', 'b', 'c', 'd'})
        for (int y : {'a', 'b', 'c', 'd'}) {
            if (x == y) continue;
            const int lx = len[size_t(x)], ly = len[size_t(y)];
            if (lx <= ly) CHECK((codes[size_t(y)] >> (ly - lx)) != codes[size_t(x)]);
        }
}

TEST(tokens_prefer_unused_bytes) {
    Bytes text = {'H', 'e', 'l', 'l', 'o', ',', ' ', 'w', 'o', 'r', 'l', 'd', '\n'};
    const TokenSet ts = TokenSet::allocate(text, 3);
    CHECK(!ts.has_escape());
    CHECK(ts[0] == 0x01 && ts[1] == 0x02 && ts[2] == 0x03);
}

TEST(tokens_escape_when_no_unused_bytes) {
    Bytes all;
    for (int i = 0; i < 256; ++i) all.push_back(uint8_t(i));
    const TokenSet ts = TokenSet::allocate(all, 2);
    CHECK(ts.has_escape());
    for (int i = 0; i < 2; ++i) CHECK(!((ts[i] >= '0' && ts[i] <= '9') || (ts[i] | 32) >= 'a' && (ts[i] | 32) <= 'z'));
    Bytes out;
    ts.write(out);
    Reader r(out);
    const TokenSet back = TokenSet::read(r, 2);
    CHECK(back[0] == ts[0] && back[1] == ts[1] && back.escape() == ts.escape());
}

TEST(tokens_reject_letter_tokens) {
    Bytes hdr = {0, 'a'};
    Reader r(hdr);
    CHECK_THROWS(TokenSet::read(r, 1));
    Bytes dup = {0, 1, 1};
    Reader r2(dup);
    CHECK_THROWS(TokenSet::read(r2, 2));
}
