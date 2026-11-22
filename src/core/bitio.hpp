// Bit-level writer/reader (MSB-first within each byte).
// SPDX-License-Identifier: MIT
#pragma once

#include "core/common.hpp"

namespace hlab {

class BitWriter {
public:
    explicit BitWriter(Bytes& out) : out_(out) {}
    // Write the low `n` bits of `v`, most significant first. n <= 32.
    void put(uint32_t v, int n) {
        for (int i = n - 1; i >= 0; --i) {
            acc_ = uint8_t((acc_ << 1) | ((v >> i) & 1));
            if (++fill_ == 8) {
                out_.push_back(acc_);
                acc_ = 0;
                fill_ = 0;
            }
        }
    }
    // Pads the final partial byte with zero bits.
    void flush() {
        if (fill_) {
            out_.push_back(uint8_t(acc_ << (8 - fill_)));
            acc_ = 0;
            fill_ = 0;
        }
    }

private:
    Bytes& out_;
    uint8_t acc_ = 0;
    int fill_ = 0;
};

class BitReader {
public:
    BitReader(const uint8_t* begin, const uint8_t* end) : p_(begin), end_(end) {}
    int bit() {
        if (left_ == 0) {
            if (p_ >= end_) throw FormatError("truncated bitstream");
            cur_ = *p_++;
            left_ = 8;
        }
        --left_;
        return (cur_ >> left_) & 1;
    }
    uint32_t get(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = (v << 1) | uint32_t(bit());
        return v;
    }

private:
    const uint8_t* p_;
    const uint8_t* end_;
    uint8_t cur_ = 0;
    int left_ = 0;
};

}  // namespace hlab
