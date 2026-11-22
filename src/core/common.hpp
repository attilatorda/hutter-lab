// hutter-lab — core utilities shared by every component.
// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace hlab {

using Bytes = std::vector<uint8_t>;

// Thrown whenever an encoded stream is malformed, truncated, or of an unknown version.
// Every decoder must throw this (never crash, never read out of bounds) on bad input.
struct FormatError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ---- little-endian / varint serialisation --------------------------------------------------

inline void put_u8(Bytes& out, uint8_t v) { out.push_back(v); }
inline void put_u32le(Bytes& out, uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i)));
}
// LEB128-style unsigned varint (7 bits per byte, low bits first).
inline void put_varint(Bytes& out, uint64_t v) {
    while (v >= 0x80) {
        out.push_back(uint8_t(v) | 0x80);
        v >>= 7;
    }
    out.push_back(uint8_t(v));
}

// Bounds-checked sequential reader over a byte range.
class Reader {
public:
    Reader(const uint8_t* begin, const uint8_t* end) : p_(begin), end_(end) {}
    explicit Reader(const Bytes& b) : p_(b.data()), end_(b.data() + b.size()) {}

    size_t remaining() const { return size_t(end_ - p_); }
    bool eof() const { return p_ >= end_; }
    const uint8_t* pos() const { return p_; }
    const uint8_t* end() const { return end_; }

    uint8_t u8() {
        if (p_ >= end_) throw FormatError("truncated stream (u8)");
        return *p_++;
    }
    uint32_t u32le() {
        if (remaining() < 4) throw FormatError("truncated stream (u32)");
        uint32_t v = uint32_t(p_[0]) | uint32_t(p_[1]) << 8 | uint32_t(p_[2]) << 16 | uint32_t(p_[3]) << 24;
        p_ += 4;
        return v;
    }
    uint64_t varint() {
        uint64_t v = 0;
        for (int shift = 0;; shift += 7) {
            if (shift > 63) throw FormatError("varint too long");
            uint8_t b = u8();
            v |= uint64_t(b & 0x7f) << shift;
            if (!(b & 0x80)) return v;
        }
    }
    // Returns a pointer to the next n bytes and advances past them.
    const uint8_t* take(size_t n) {
        if (remaining() < n) throw FormatError("truncated stream (take)");
        const uint8_t* r = p_;
        p_ += n;
        return r;
    }

private:
    const uint8_t* p_;
    const uint8_t* end_;
};

// Guard against absurd declared sizes in corrupted headers (prevents huge allocations).
constexpr uint64_t kMaxDeclaredSize = uint64_t(1) << 34;  // 16 GiB
inline void check_declared_size(uint64_t n) {
    if (n > kMaxDeclaredSize) throw FormatError("declared size is implausibly large");
}

// ---- misc --------------------------------------------------------------------------------

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0);
inline uint32_t crc32(const Bytes& b) { return crc32(b.data(), b.size()); }

Bytes read_file(const std::string& path);
void write_file(const std::string& path, const Bytes& data);

// Peak resident set / working set of the current process in bytes (0 if unavailable).
uint64_t peak_memory_bytes();

// Monotonic wall-clock seconds.
double now_seconds();

}  // namespace hlab
