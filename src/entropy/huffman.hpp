// Static canonical Huffman coding (order 0) with length-limited codes.
// SPDX-License-Identifier: MIT
#pragma once

#include <array>

#include "core/common.hpp"

namespace hlab::huffman {

constexpr int kMaxLen = 15;

// Optimal (or, if the limit binds, near-optimal) prefix-code lengths for the given frequencies.
// Symbols with zero frequency get length 0. A single used symbol gets length 1.
std::array<uint8_t, 256> code_lengths(const std::array<uint64_t, 256>& freq, int max_len = kMaxLen);

// Canonical code assignment (codes are MSB-first, ordered by (length, symbol)).
std::array<uint32_t, 256> canonical_codes(const std::array<uint8_t, 256>& lengths);

// Payload format: 128 bytes of packed 4-bit code lengths (symbol 2i in the high nibble), then the
// MSB-first bitstream padded with zero bits. The symbol count is stored by the codec container.
Bytes encode(const Bytes& in);
Bytes decode(Reader& r, size_t n);

// Total coded bits (excluding header) for `freq` under `lengths`.
uint64_t coded_bits(const std::array<uint64_t, 256>& freq, const std::array<uint8_t, 256>& lengths);

}  // namespace hlab::huffman
