// SPDX-License-Identifier: MIT
#include "compressors/codec.hpp"

#include <stdexcept>

#include "entropy/arith.hpp"
#include "entropy/huffman.hpp"
#include "models/cm_parts.hpp"

namespace hlab {

namespace {
constexpr uint8_t kMagic0 = 'H', kMagic1 = 'C', kVersion = 1;
enum CodecId : uint8_t { kStore = 0, kHuff0 = 1, kAc0 = 2, kAc1 = 3, kAc2 = 4, kCm = 5 };

// Order-k adaptive binary-decomposed model: one counter per (context, partial byte).
class OrderModel {
public:
    explicit OrderModel(int order) : order_(order), t_(size_t(1) << (8 * order + 8), cm::Counter::kInit) {}
    int p() const { return cm::Counter::p16(t_[idx()]); }
    void update(int bit) {
        cm::Counter::update(t_[idx()], bit, order_ == 0 ? 1023 : 255);
        c0_ = (c0_ << 1) | uint32_t(bit);
        if (c0_ >= 256) {
            hist_ = (hist_ << 8) | (c0_ & 0xff);
            c0_ = 1;
        }
    }

private:
    size_t idx() const {
        const uint32_t ctx = order_ == 0 ? 0 : uint32_t(hist_ & ((uint32_t(1) << (8 * order_)) - 1));
        return (size_t(ctx) << 8) | c0_;
    }
    int order_;
    std::vector<uint32_t> t_;
    uint32_t c0_ = 1;
    uint32_t hist_ = 0;
};
}  // namespace

Bytes order_ac_compress(const Bytes& in, int order) {
    Bytes out;
    OrderModel m(order);
    ArithEncoder enc(out);
    for (uint8_t c : in)
        for (int i = 7; i >= 0; --i) {
            const int bit = (c >> i) & 1;
            enc.encode(bit, clamp_p16(m.p()));
            m.update(bit);
        }
    enc.flush();
    return out;
}

Bytes order_ac_decompress(Reader& r, size_t n, int order) {
    OrderModel m(order);
    ArithDecoder dec(r.pos(), r.end());
    Bytes out;
    out.reserve(n);
    for (size_t k = 0; k < n; ++k) {
        uint32_t c = 0;
        for (int i = 0; i < 8; ++i) {
            const int bit = dec.decode(clamp_p16(m.p()));
            m.update(bit);
            c = (c << 1) | uint32_t(bit);
        }
        out.push_back(uint8_t(c));
        if (dec.overrun() > 8) throw FormatError("ac: truncated stream");
    }
    return out;
}

std::vector<std::string> codec_names() { return {"store", "huff0", "ac0", "ac1", "ac2", "cm"}; }

Bytes codec_compress(const std::string& spec, const Bytes& in) {
    const size_t colon = spec.find(':');
    const std::string name = spec.substr(0, colon);
    const std::string arg = colon == std::string::npos ? "" : spec.substr(colon + 1);
    Bytes out{kMagic0, kMagic1, kVersion, 0};
    put_varint(out, in.size());
    put_u32le(out, crc32(in));
    Bytes payload;
    if (name == "store") {
        out[3] = kStore;
        payload = in;
    } else if (name == "huff0") {
        out[3] = kHuff0;
        payload = huffman::encode(in);
    } else if (name == "ac0" || name == "ac1" || name == "ac2") {
        const int order = name[2] - '0';
        out[3] = uint8_t(kAc0 + order);
        payload = order_ac_compress(in, order);
    } else if (name == "cm") {
        out[3] = kCm;
        const size_t c2 = arg.find(':');
        const int bits = arg.empty() ? 22 : std::stoi(arg.substr(0, c2));
        const int flags = c2 == std::string::npos ? 0 : std::stoi(arg.substr(c2 + 1));
        if (bits < 16 || bits > 28) throw std::invalid_argument("cm: table bits must be 16..28");
        payload = cm_compress(in, bits, flags);
    } else {
        throw std::invalid_argument("unknown codec: " + spec);
    }
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

Bytes codec_decompress(const Bytes& in) {
    Reader r(in);
    if (r.u8() != kMagic0 || r.u8() != kMagic1) throw FormatError("not a codec stream");
    if (r.u8() != kVersion) throw FormatError("unsupported codec container version");
    const uint8_t id = r.u8();
    const uint64_t n = r.varint();
    check_declared_size(n);
    const uint32_t crc = r.u32le();
    Bytes out;
    switch (id) {
        case kStore:
            if (r.remaining() != n) throw FormatError("store: size mismatch");
            out.assign(r.pos(), r.end());
            break;
        case kHuff0: out = huffman::decode(r, size_t(n)); break;
        case kAc0:
        case kAc1:
        case kAc2: out = order_ac_decompress(r, size_t(n), id - kAc0); break;
        case kCm: out = cm_decompress(r, size_t(n)); break;
        default: throw FormatError("unknown codec id " + std::to_string(id));
    }
    if (crc32(out) != crc) throw FormatError("CRC mismatch after decompression");
    return out;
}

}  // namespace hlab
