// Entropy-coding back ends ("codecs") and their container format.
//
// Container: 'H' 'C' <version=1> <codec-id> <varint original-size> <u32 CRC-32 of original> <payload>
//
// Codecs (spec -> id):
//   store      0  raw copy (measures container overhead)
//   huff0      1  static canonical Huffman, order 0 (128-byte code-length header)
//   ac0        2  adaptive binary-decomposed arithmetic coding, order 0
//   ac1        3  same, order 1 (context = previous byte)
//   ac2        4  same, order 2 (context = previous two bytes)
//   cm[:bits[:flags]] 5  context mixing (see cm.cpp); bits = log2 entries per hashed table (default 22),
//                        flags = feature bits (1 fold, 2 sparse, 4 text, 8 mix2; default 0)
// SPDX-License-Identifier: MIT
#pragma once

#include <string>
#include <vector>

#include "core/common.hpp"

namespace hlab {

Bytes codec_compress(const std::string& spec, const Bytes& in);
Bytes codec_decompress(const Bytes& in);
std::vector<std::string> codec_names();

// Raw codec entry points (payload only).
Bytes cm_compress(const Bytes& in, int hbits, int flags);
Bytes cm_decompress(Reader& r, size_t n);
// Exact model cost in bits of every input byte under hcm (no coding; for attribution analyses).
std::vector<float> cm_costmap(const Bytes& in, int hbits, int flags);
Bytes order_ac_compress(const Bytes& in, int order);
Bytes order_ac_decompress(Reader& r, size_t n, int order);

}  // namespace hlab
