// Binary arithmetic coder (32-bit, carry-less, byte-oriented output).
//
// The interval [x1, x2] is split in proportion to P(bit = 1) given with 16-bit precision. Leading
// bytes on which x1 and x2 agree are shifted out. This is the coder structure used by the PAQ
// family (Mahoney); implemented here from the published description. Coding loss vs. the ideal
// -log2(p) is far below 0.01% for probabilities clamped to [1/65536, 65535/65536].
// SPDX-License-Identifier: MIT
#pragma once

#include "core/common.hpp"

namespace hlab {

class ArithEncoder {
public:
    explicit ArithEncoder(Bytes& out) : out_(out) {}
    // p1: probability that bit == 1, scaled to (0, 65536).
    void encode(int bit, uint32_t p1) {
        const uint32_t xmid = x1_ + uint32_t((uint64_t(x2_ - x1_) * p1) >> 16);
        if (bit)
            x2_ = xmid;
        else
            x1_ = xmid + 1;
        while (((x1_ ^ x2_) & 0xff000000u) == 0) {
            out_.push_back(uint8_t(x2_ >> 24));
            x1_ <<= 8;
            x2_ = (x2_ << 8) | 255;
        }
    }
    void flush() {
        for (int i = 0; i < 4; ++i) {
            out_.push_back(uint8_t(x1_ >> 24));
            x1_ <<= 8;
        }
    }

private:
    Bytes& out_;
    uint32_t x1_ = 0, x2_ = 0xffffffffu;
};

class ArithDecoder {
public:
    ArithDecoder(const uint8_t* begin, const uint8_t* end) : p_(begin), end_(end) {
        for (int i = 0; i < 4; ++i) x_ = (x_ << 8) | next();
    }
    int decode(uint32_t p1) {
        const uint32_t xmid = x1_ + uint32_t((uint64_t(x2_ - x1_) * p1) >> 16);
        const int bit = x_ <= xmid;
        if (bit)
            x2_ = xmid;
        else
            x1_ = xmid + 1;
        while (((x1_ ^ x2_) & 0xff000000u) == 0) {
            x1_ <<= 8;
            x2_ = (x2_ << 8) | 255;
            x_ = (x_ << 8) | next();
        }
        return bit;
    }
    // Bytes read past the end of the stream (> 4 indicates a truncated/corrupt stream).
    size_t overrun() const { return overrun_; }

private:
    uint32_t next() {
        if (p_ < end_) return *p_++;
        ++overrun_;
        return 0;
    }
    const uint8_t* p_;
    const uint8_t* end_;
    uint32_t x1_ = 0, x2_ = 0xffffffffu, x_ = 0;
    size_t overrun_ = 0;
};

inline uint32_t clamp_p16(int p) { return uint32_t(p < 32 ? 32 : p > 65504 ? 65504 : p); }

}  // namespace hlab
