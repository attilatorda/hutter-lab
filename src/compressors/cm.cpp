// "hcm" — a compact bitwise context-mixing compressor (codec id 5), used as the strong downstream
// model for evaluating transforms, and as the Track C ablation platform. Architecture (lpaq-like,
// code original):
//
//   inputs (logit domain) : order-0, order-1 (direct tables); order-2, 3, 4, 6, word, word-bigram
//                           (hashed, nibble-bucketed, 2-way associative with checksums);
//                           match model (longest recent match of >= 6 bytes); bias
//   optional features (bit flags, stored in the stream so the decoder builds the same model):
//     1  FOLD   : case-folded order-3 and order-5 contexts (A-Z mapped to a-z)
//     2  SPARSE : sparse contexts (bytes 2-3 skipping byte 1; bytes 1 and 3)
//     4  TEXT   : wiki-structure state (inside [[..]], {{..}}, <..>/&lt;..&gt;) x first byte of
//                 the line x previous byte; and state x order-3
//     8  MIX2   : second mixer selected by the previous byte; outputs averaged in the logit domain
//    16  HIST   : per-slot bit history (last <= 9 bits) mapped to a second prediction per model
//    32  CAPS   : case-folded word x capitalisation state of the current and previous word
//   mixer                 : 1 layer, weight set selected by (match state, partial byte c0)
//   SSE                   : APM(c0) and APM(c0, c1), averaged with the mixer output
//   coder                 : 32-bit binary arithmetic coder
//
// Payload: <hbits u8> <flags u8> <arithmetic-coded bits>
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <cmath>
#include <cstring>

#include "compressors/codec.hpp"
#include "entropy/arith.hpp"
#include "models/cm_parts.hpp"

namespace hlab {

namespace {

using cm::APM;
using cm::Counter;
using cm::hash32;
using cm::Mixer;
using cm::stretch;

enum CmFlags : int { kFold = 1, kSparse = 2, kText = 4, kMix2 = 8, kHist = 16, kCaps = 32, kAllFlags = 63 };

// HIST slot layout: [31:16] probability p16, [15:10] count n (<= 63), [9:0] bit history with a
// sentinel 1 above the most recent <= 9 bits. A per-model HistMap turns the history into a second
// prediction (the role PAQ's bit-history state machines + StateMaps play).
constexpr uint32_t kHistInit = (uint32_t(32768) << 16) | 1;

inline void hist_update(uint32_t& s, int y) {
    const int n = int((s >> 10) & 63);
    const int32_t p = int32_t(s >> 16);
    const int32_t target = y ? 65535 : 0;
    const int32_t np = p + int32_t((int64_t(target - p) * Counter::recip()[size_t(n)]) >> 16);
    uint32_t h = ((s & 1023) << 1) | uint32_t(y);
    if (h >= 1024) h = (h & 511) | 512;
    s = (uint32_t(np) << 16) | (uint32_t(n < 63 ? n + 1 : 63) << 10) | h;
}

inline bool word_char(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128; }
inline uint8_t fold(uint8_t c) { return (c >= 'A' && c <= 'Z') ? uint8_t(c + 32) : c; }

class HashedTable {
public:
    explicit HashedTable(int bits, bool hist = false)
        : t_((size_t(1) << bits) + 16, 0), mask_((uint32_t(1) << bits) - 1), init_(hist ? kHistInit : Counter::kInit),
          pri_shift_(hist ? 10 : 0), pri_mask_(hist ? 63 : 1023) {
        // Align to a 64-byte boundary so that a 16-entry bucket is one cache line.
        const uintptr_t a = reinterpret_cast<uintptr_t>(t_.data());
        base_ = t_.data() + ((64 - (a & 63)) & 63) / sizeof(uint32_t);
    }
    // Returns a 16-entry bucket for hash h; slot 0 holds the checksum, slots 1..15 counters.
    uint32_t* bucket(uint32_t h) {
        const uint32_t chk = (h & 0xff) | 0x100;  // never 0, distinguishes from empty
        // h >> 8 supplies 24 index bits; tables above 2^24 entries take up to 4 more bits from a
        // re-hash of h (bits <= 24 index exactly as before, keeping earlier results reproducible).
        const uint32_t ext = (h * 0x9E3779B1u) >> 28;
        const uint32_t i = ((h >> 8) | (ext << 24)) & mask_ & ~15u;
        uint32_t* a = base_ + i;
        if (a[0] == chk) return a;
        uint32_t* b = base_ + (i ^ 16u);
        if (b[0] == chk) return b;
        // replace the less-used bucket (count of the nibble's first node)
        uint32_t* v = ((a[1] >> pri_shift_) & pri_mask_) <= ((b[1] >> pri_shift_) & pri_mask_) ? a : b;
        v[0] = chk;
        for (int k = 1; k < 16; ++k) v[k] = init_;
        return v;
    }

private:
    std::vector<uint32_t> t_;
    uint32_t* base_;
    uint32_t mask_;
    uint32_t init_;
    int pri_shift_;
    uint32_t pri_mask_;
};

int hashed_count(int flags) {
    return 6 + ((flags & kFold) ? 2 : 0) + ((flags & kSparse) ? 2 : 0) + ((flags & kText) ? 2 : 0) + ((flags & kCaps) ? 1 : 0);
}

class Predictor {
public:
    static constexpr int kMaxHashed = 16;

    Predictor(int hbits, int flags, size_t n)
        : flags_(flags),
          nh_(hashed_count(flags)),
          t0_(256, Counter::kInit),
          t1_(65536, Counter::kInit),
          mtab_(size_t(1) << kMatchBits, 0),
          msm_(64, Counter::kInit),
          use_hist_((flags & kHist) != 0),
          hsm_(use_hist_ ? size_t(nh_) * 1024 : 0, Counter::kInit),
          mixer_(ninputs(), 256 * 3, 0.02f, 0.3f),
          mixer2_((flags & kMix2) ? ninputs() : 1, (flags & kMix2) ? 256 : 1, 0.02f, 0.3f),
          a1_(256, 7),
          a2_(65536, 7) {
        for (int i = 0; i < nh_; ++i) ht_.emplace_back(hbits, use_hist_);
        buf_.reserve(n);
        start_nibble();
        compute();
    }

    int p() const { return pr_; }

    // mixer inputs: order 0, order 1, hashed models (x2 with HIST), match, bias
    int ninputs() const { return 2 + nh_ * (use_hist_ ? 2 : 1) + 2; }

    void update(int y) {
        // --- learn
        Counter::update(t0_[c0_], y, 1023);
        Counter::update(t1_[(uint32_t(c1_) << 8) | c0_], y, 1023);
        if (use_hist_) {
            for (int i = 0; i < nh_; ++i) {
                uint32_t& s = slot_[i][nib_];
                Counter::update(hsm_[size_t(i) * 1024 + (s & 1023)], y, 1023);
                hist_update(s, y);
            }
        } else {
            for (int i = 0; i < nh_; ++i) Counter::update(slot_[i][nib_], y, 255);
        }
        if (mcur_) Counter::update(*mcur_, y, 1023);
        mixer_.update(y);
        if (flags_ & kMix2) mixer2_.update(y);
        a1_.update(y);
        a2_.update(y);

        // --- advance bit state
        c0_ = (c0_ << 1) | uint32_t(y);
        nib_ = (nib_ << 1) | y;
        ++bitpos_;
        if (bitpos_ == 8) {
            end_byte(uint8_t(c0_ & 0xff));
            c0_ = 1;
            bitpos_ = 0;
            start_nibble();
        } else if (bitpos_ == 4) {
            start_nibble();
        }
        compute();
    }

private:
    static constexpr int kMatchBits = 22;
    static constexpr int kMinLen = 6;

    void end_byte(uint8_t c) {
        buf_.push_back(c);
        const uint8_t prev = c1_;
        c2_ = c1_;
        c1_ = c;
        hist_ = (hist_ << 8) | c;
        fhist_ = (fhist_ << 8) | fold(c);
        if (word_char(c)) {
            // capitalisation state of the current word: 1 = Capitalised, 2 = ALLCAPS so far, 3 = mixed
            const bool up = c >= 'A' && c <= 'Z';
            if (!word_)
                cap_ = up ? 1 : 0;
            else if (up && cap_ == 1 && wordlen_ == 1)
                cap_ = 2;
            else if (up ? cap_ != 2 : cap_ == 2)
                cap_ = 3;
            ++wordlen_;
            word_ = (word_ + fold(c) + 1) * 0x2F0B3A49u;
        } else if (word_) {
            prevword_ = word_;
            prevcap_ = cap_;
            word_ = 0;
            cap_ = 0;
            wordlen_ = 0;
        }
        // wiki structure state
        if (c == '[' && prev == '[') in_link_ = 1;
        if (c == ']' && prev == ']') in_link_ = 0;
        if (c == '{' && prev == '{') in_tmpl_ = 1;
        if (c == '}' && prev == '}') in_tmpl_ = 0;
        if (c == '<' || (c == 't' && prev == 'l' && (hist_ >> 16 & 0xff) == '&')) in_tag_ = 1;
        if (c == '>' || (c == ';' && prev == 't' && (hist_ >> 16 & 0xff) == 'g')) in_tag_ = 0;
        if (c == '\n') {
            line_first_ = 0;
            at_line_start_ = true;
        } else if (at_line_start_) {
            line_first_ = c;
            at_line_start_ = false;
        }

        const uint64_t h = hist_;
        int k = 0;
        ctx_[k++] = hash32(h & 0xffff, 2);
        ctx_[k++] = hash32(h & 0xffffff, 3);
        ctx_[k++] = hash32(h & 0xffffffffull, 4);
        ctx_[k++] = hash32(h & 0xffffffffffffull, 6);
        ctx_[k++] = hash32(uint64_t(word_) << 8 | (word_ ? 0 : c), 7);
        ctx_[k++] = hash32(uint64_t(word_) << 32 | prevword_, 8);
        if (flags_ & kFold) {
            ctx_[k++] = hash32(fhist_ & 0xffffff, 13);
            ctx_[k++] = hash32(fhist_ & 0xffffffffffull, 15);
        }
        if (flags_ & kSparse) {
            ctx_[k++] = hash32((h >> 8) & 0xffff, 20);
            ctx_[k++] = hash32(h & 0xff00ff, 21);
        }
        if (flags_ & kText) {
            const uint32_t st = uint32_t(in_link_ | in_tmpl_ << 1 | in_tag_ << 2);
            ctx_[k++] = hash32(uint64_t(st) << 16 | uint64_t(line_first_) << 8 | c, 30);
            ctx_[k++] = hash32(uint64_t(st) << 32 | (h & 0xffffff), 31);
        }
        if (flags_ & kCaps) ctx_[k++] = hash32(uint64_t(word_) << 24 | uint64_t(cap_) << 16 | prevcap_ << 8 | (word_ ? 0 : c), 40);

        // match model
        const size_t pos = buf_.size();
        if (mlen_ > 0 && buf_[mptr_] == c) {
            ++mptr_;
            if (mlen_ < 65535) ++mlen_;
        } else {
            mlen_ = 0;
        }
        if (pos >= size_t(kMinLen)) {
            const uint32_t hm = hash32(h & 0xffffffffffffull, 99) >> (32 - kMatchBits);
            if (mlen_ == 0) {
                const uint32_t cand = mtab_[hm];
                if (cand > 0) {
                    int L = 0;
                    while (L < 400 && size_t(L) < cand && buf_[cand - 1 - size_t(L)] == buf_[pos - 1 - size_t(L)]) ++L;
                    if (L >= kMinLen) {
                        mlen_ = L;
                        mptr_ = cand;
                    }
                }
            }
            mtab_[hm] = uint32_t(pos);
        }
        mbyte_ = mlen_ > 0 ? buf_[mptr_] : 0;
    }

    void start_nibble() {
        nib_ = 1;
        for (int i = 0; i < nh_; ++i) slot_[i] = ht_[size_t(i)].bucket(ctx_[i] + c0_ * 0x9E3779B1u);
    }

    void add_input(float x) {
        mixer_.add(x);
        if (flags_ & kMix2) mixer2_.add(x);
    }

    void compute() {
        add_input(stretch(Counter::p16(t0_[c0_])));
        add_input(stretch(Counter::p16(t1_[(uint32_t(c1_) << 8) | c0_])));
        for (int i = 0; i < nh_; ++i) {
            const uint32_t s = slot_[i][nib_];
            add_input(stretch(Counter::p16(s)));  // top 16 bits are the probability in both layouts
            if (use_hist_) add_input(stretch(Counter::p16(hsm_[size_t(i) * 1024 + (s & 1023)])));
        }
        int mstate = 0;
        mcur_ = nullptr;
        if (mlen_ > 0 && ((uint32_t(mbyte_) | 256) >> (8 - bitpos_)) == c0_) {
            const int expected = (mbyte_ >> (7 - bitpos_)) & 1;
            const int lb = mlen_ < 16 ? mlen_ : 16 + std::min((mlen_ - 16) >> 4, 15);
            mcur_ = &msm_[size_t(lb * 2 + expected)];
            add_input(stretch(Counter::p16(*mcur_)));
            mstate = mlen_ < 16 ? 1 : 2;
        } else {
            add_input(0.f);
        }
        add_input(0.25f);
        mixer_.set_context(int(c0_) + 256 * mstate);
        int pm = mixer_.p();
        if (flags_ & kMix2) {
            mixer2_.set_context(c1_);
            const int pm2 = mixer2_.p();
            pm = cm::squash16(0.5f * (stretch(pm) + stretch(pm2)));
        }
        const int p1 = a1_.p(pm, int(c0_));
        const int p2 = a2_.p(pm, int(c0_ | (uint32_t(c1_) << 8)));
        pr_ = (pm + p1 + 2 * p2 + 2) >> 2;
    }

    int flags_;
    int nh_;
    std::vector<uint32_t> t0_, t1_;
    std::vector<HashedTable> ht_;
    uint32_t ctx_[kMaxHashed] = {};
    uint32_t* slot_[kMaxHashed] = {};
    std::vector<uint32_t> mtab_;
    std::vector<uint32_t> msm_;
    bool use_hist_;
    std::vector<uint32_t> hsm_;  // per hashed model: bit history -> adaptive probability
    uint32_t* mcur_ = nullptr;
    Mixer mixer_, mixer2_;
    APM a1_, a2_;
    Bytes buf_;
    uint64_t hist_ = 0, fhist_ = 0;
    uint32_t c0_ = 1;
    int nib_ = 1;
    int bitpos_ = 0;
    uint8_t c1_ = 0, c2_ = 0;
    uint32_t word_ = 0, prevword_ = 0;
    uint32_t in_link_ = 0, in_tmpl_ = 0, in_tag_ = 0;
    uint32_t cap_ = 0, prevcap_ = 0, wordlen_ = 0;
    uint8_t line_first_ = 0;
    bool at_line_start_ = true;
    size_t mptr_ = 0;
    int mlen_ = 0;
    uint8_t mbyte_ = 0;
    int pr_ = 32768;
};

}  // namespace

Bytes cm_compress(const Bytes& in, int hbits, int flags) {
    if (flags < 0 || flags > kAllFlags) throw std::invalid_argument("cm: unknown feature flags");
    Bytes out;
    out.push_back(uint8_t(hbits));
    out.push_back(uint8_t(flags));
    Predictor pred(hbits, flags, in.size());
    ArithEncoder enc(out);
    for (uint8_t c : in)
        for (int i = 7; i >= 0; --i) {
            const int bit = (c >> i) & 1;
            enc.encode(bit, clamp_p16(pred.p()));
            pred.update(bit);
        }
    enc.flush();
    return out;
}

std::vector<float> cm_costmap(const Bytes& in, int hbits, int flags) {
    if (flags < 0 || flags > kAllFlags) throw std::invalid_argument("cm: unknown feature flags");
    Predictor pred(hbits, flags, in.size());
    std::vector<float> cost(in.size());
    for (size_t k = 0; k < in.size(); ++k) {
        double bits = 0;
        for (int i = 7; i >= 0; --i) {
            const int bit = (in[k] >> i) & 1;
            const double p1 = clamp_p16(pred.p()) / 65536.0;
            bits -= std::log2(bit ? p1 : 1.0 - p1);
            pred.update(bit);
        }
        cost[k] = float(bits);
    }
    return cost;
}

Bytes cm_decompress(Reader& r, size_t n) {
    const int hbits = r.u8();
    if (hbits < 16 || hbits > 28) throw FormatError("cm: bad table size");
    const int flags = r.u8();
    if (flags > kAllFlags) throw FormatError("cm: unknown feature flags");
    Predictor pred(hbits, flags, std::min<size_t>(n, size_t(1) << 26));
    ArithDecoder dec(r.pos(), r.end());
    Bytes out;
    out.reserve(std::min<size_t>(n, size_t(1) << 26));
    for (size_t k = 0; k < n; ++k) {
        uint32_t c = 0;
        for (int i = 0; i < 8; ++i) {
            const int bit = dec.decode(clamp_p16(pred.p()));
            pred.update(bit);
            c = (c << 1) | uint32_t(bit);
        }
        out.push_back(uint8_t(c));
        if (dec.overrun() > 8) throw FormatError("cm: truncated stream");
    }
    return out;
}

}  // namespace hlab
