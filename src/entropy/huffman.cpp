// SPDX-License-Identifier: MIT
#include "entropy/huffman.hpp"

#include <algorithm>
#include <queue>
#include <tuple>
#include <vector>

#include "core/bitio.hpp"

namespace hlab::huffman {

std::array<uint8_t, 256> code_lengths(const std::array<uint64_t, 256>& freq_in, int max_len) {
    std::array<uint8_t, 256> len{};
    std::vector<int> used;
    for (int s = 0; s < 256; ++s)
        if (freq_in[size_t(s)]) used.push_back(s);
    if (used.empty()) return len;
    if (used.size() == 1) {
        len[size_t(used[0])] = 1;
        return len;
    }
    std::array<uint64_t, 256> f = freq_in;
    while (true) {
        // Classic Huffman construction; ties broken by node id for determinism.
        struct Node {
            uint64_t w;
            int parent;
        };
        std::vector<Node> nodes;
        using Item = std::tuple<uint64_t, int>;  // (weight, node id)
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        for (int s : used) {
            nodes.push_back({f[size_t(s)], -1});
            pq.emplace(f[size_t(s)], int(nodes.size()) - 1);
        }
        while (pq.size() > 1) {
            auto [wa, a] = pq.top();
            pq.pop();
            auto [wb, b] = pq.top();
            pq.pop();
            nodes.push_back({wa + wb, -1});
            const int id = int(nodes.size()) - 1;
            nodes[size_t(a)].parent = id;
            nodes[size_t(b)].parent = id;
            pq.emplace(wa + wb, id);
        }
        int maxd = 0;
        for (size_t k = 0; k < used.size(); ++k) {
            int d = 0;
            for (int x = int(k); nodes[size_t(x)].parent >= 0; x = nodes[size_t(x)].parent) ++d;
            len[size_t(used[k])] = uint8_t(std::min(d, 255));
            maxd = std::max(maxd, d);
        }
        if (maxd <= max_len) return len;
        // Flatten the distribution and retry (keeps every used symbol non-zero).
        for (int s : used) f[size_t(s)] = (f[size_t(s)] >> 1) | 1;
    }
}

std::array<uint32_t, 256> canonical_codes(const std::array<uint8_t, 256>& lengths) {
    // DEFLATE-style canonical assignment; count[0] stays 0 so unused symbols do not contribute.
    std::array<uint32_t, kMaxLen + 2> count{};
    for (uint8_t l : lengths)
        if (l) ++count[l];
    std::array<uint32_t, kMaxLen + 2> next{};
    std::array<uint32_t, 256> codes{};
    uint32_t code = 0;
    for (int bits = 1; bits <= kMaxLen; ++bits) {
        code = (code + count[size_t(bits - 1)]) << 1;
        next[size_t(bits)] = code;
    }
    for (int s = 0; s < 256; ++s) {
        const uint8_t l = lengths[size_t(s)];
        if (l) codes[size_t(s)] = next[l]++;
    }
    return codes;
}

uint64_t coded_bits(const std::array<uint64_t, 256>& freq, const std::array<uint8_t, 256>& lengths) {
    uint64_t bits = 0;
    for (int s = 0; s < 256; ++s) bits += freq[size_t(s)] * lengths[size_t(s)];
    return bits;
}

Bytes encode(const Bytes& in) {
    std::array<uint64_t, 256> freq{};
    for (uint8_t b : in) ++freq[b];
    const auto lengths = code_lengths(freq);
    const auto codes = canonical_codes(lengths);
    Bytes out;
    out.reserve(128 + in.size() / 2);
    for (int s = 0; s < 256; s += 2) out.push_back(uint8_t(lengths[size_t(s)] << 4 | lengths[size_t(s + 1)]));
    BitWriter bw(out);
    for (uint8_t b : in) bw.put(codes[b], lengths[b]);
    bw.flush();
    return out;
}

Bytes decode(Reader& r, size_t n) {
    std::array<uint8_t, 256> lengths{};
    for (int s = 0; s < 256; s += 2) {
        const uint8_t v = r.u8();
        lengths[size_t(s)] = v >> 4;
        lengths[size_t(s + 1)] = v & 15;
    }
    // Validate the Kraft inequality (sum 2^-l <= 1) so decoding is well defined.
    std::array<int, kMaxLen + 1> count{};
    std::vector<uint8_t> sorted;  // symbols ordered by (length, symbol)
    uint64_t kraft = 0;
    for (int s = 0; s < 256; ++s)
        if (lengths[size_t(s)]) {
            ++count[lengths[size_t(s)]];
            kraft += uint64_t(1) << (kMaxLen - lengths[size_t(s)]);
        }
    if (kraft > (uint64_t(1) << kMaxLen)) throw FormatError("huffman: over-subscribed code");
    for (int l = 1; l <= kMaxLen; ++l)
        for (int s = 0; s < 256; ++s)
            if (lengths[size_t(s)] == l) sorted.push_back(uint8_t(s));
    if (n > 0 && sorted.empty()) throw FormatError("huffman: empty code for non-empty data");

    Bytes out;
    out.reserve(n);
    BitReader br(r.pos(), r.end());
    for (size_t i = 0; i < n; ++i) {
        // puff-style canonical decoding
        int code = 0, first = 0, index = 0;
        int l = 1;
        for (; l <= kMaxLen; ++l) {
            code |= br.bit();
            const int c = count[size_t(l)];
            if (code - first < c) {
                out.push_back(sorted[size_t(index + code - first)]);
                break;
            }
            index += c;
            first += c;
            first <<= 1;
            code <<= 1;
        }
        if (l > kMaxLen) throw FormatError("huffman: invalid code in bitstream");
    }
    return out;
}

}  // namespace hlab::huffman
