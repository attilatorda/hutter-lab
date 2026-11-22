// Punctuation + space folding (stage id 0x02).
//
// For each punctuation byte X in the configured set (default ","), the frequent pair "X " is
// represented with fewer symbols. Three exception mechanisms are compared:
//
//   pair : "X " -> T_X (a new token per X). A bare X stays the literal X (the exception is implicit,
//          because the original symbol remains available).                      tokens {T_X...}
//   exc  : the byte X now *means* "X "; a bare X is written as EXC X.            tokens {EXC}
//          (Information-theoretically a relabelling of `pair`, but it keeps X's byte identity for
//           the frequent case, which matters for byte/bit-context models.)
//   side : spaces after X are removed from the main stream; one bit per X ("was a space
//          following?") goes to a packed side stream appended after the main stream. No tokens.
//
// Space is never a member of the set. The transform is purely syntactic, so it is exact on any
// input (decimal points, URLs, abbreviations etc. need no linguistic special-casing).
//
// Header: <0x02> <version=1> <mode> <n> <n set bytes> [<TokenSet>] payload
//   side payload: <varint main_len> <main bytes> <ceil(count/8) bitmap bytes, MSB first>
// SPDX-License-Identifier: MIT
#include <array>

#include "core/bitio.hpp"
#include "transforms/tokens.hpp"
#include "transforms/transform.hpp"

namespace hlab {

namespace {

constexpr uint8_t kPunctVersion = 1;
enum PunctMode : uint8_t { kPair = 0, kExc = 1, kSide = 2 };
const char* kPunctNames[] = {"pair", "exc", "side"};

int punct_tokens(uint8_t mode, size_t nset) {
    switch (mode) {
        case kPair: return int(nset);
        case kExc: return 1;
        case kSide: return 0;
    }
    throw FormatError("unknown punct mode");
}

class PunctTransform final : public Transform {
public:
    PunctTransform(uint8_t mode, std::string set) : mode_(mode), set_(std::move(set)) {
        if (set_.empty() || set_.size() > 32) throw std::invalid_argument("punct: set must have 1..32 bytes");
        if (set_.find(' ') != std::string::npos) throw std::invalid_argument("punct: set must not contain space");
        idx_.fill(-1);
        for (size_t i = 0; i < set_.size(); ++i) {
            const uint8_t c = uint8_t(set_[i]);
            if (is_alpha(c) || (c >= '0' && c <= '9')) throw std::invalid_argument("punct: letters/digits not allowed");
            if (idx_[c] >= 0) throw std::invalid_argument("punct: duplicate byte in set");
            idx_[c] = int(i);
        }
    }

    std::string spec() const override { return std::string("punct:") + kPunctNames[mode_] + ":" + set_; }

    Bytes encode(const Bytes& in) const override {
        const size_t n = in.size();
        Bytes out;
        out.reserve(n + 64);
        out.push_back(uint8_t(StageId::Punct));
        out.push_back(kPunctVersion);
        out.push_back(mode_);
        out.push_back(uint8_t(set_.size()));
        out.insert(out.end(), set_.begin(), set_.end());

        if (mode_ == kSide) {
            Bytes main;
            main.reserve(n);
            Bytes bits;
            BitWriter bw(bits);
            for (size_t i = 0; i < n; ++i) {
                main.push_back(in[i]);
                if (idx_[in[i]] >= 0) {
                    const bool sp = i + 1 < n && in[i + 1] == ' ';
                    bw.put(sp ? 1 : 0, 1);
                    if (sp) ++i;
                }
            }
            bw.flush();
            put_varint(out, main.size());
            out.insert(out.end(), main.begin(), main.end());
            out.insert(out.end(), bits.begin(), bits.end());
            return out;
        }

        const TokenSet ts = TokenSet::allocate(in, punct_tokens(mode_, set_.size()), set_ + " ");
        ts.write(out);
        for (size_t i = 0; i < n; ++i) {
            const uint8_t b = in[i];
            const int x = idx_[b];
            if (x < 0) {
                ts.emit(out, b);
                continue;
            }
            const bool sp = i + 1 < n && in[i + 1] == ' ';
            if (mode_ == kPair) {
                if (sp) {
                    out.push_back(ts[x]);
                    ++i;
                } else {
                    out.push_back(b);
                }
            } else {  // kExc
                if (sp) {
                    out.push_back(b);
                    ++i;
                } else {
                    out.push_back(ts[0]);
                    out.push_back(b);
                }
            }
        }
        return out;
    }

private:
    uint8_t mode_;
    std::string set_;
    std::array<int, 256> idx_{};
};

}  // namespace

std::unique_ptr<Transform> make_punct(const std::string& mode, const std::string& arg) {
    const std::string set = arg.empty() ? std::string(",") : arg;
    for (uint8_t m = 0; m < 3; ++m)
        if (mode == kPunctNames[m] || (mode.empty() && m == kPair)) return std::make_unique<PunctTransform>(m, set);
    throw std::invalid_argument("unknown punct mode: " + mode);
}

Bytes punct_decode(Reader& r) {
    if (r.u8() != kPunctVersion) throw FormatError("unsupported punct transform version");
    const uint8_t mode = r.u8();
    if (mode > kSide) throw FormatError("unknown punct mode");
    const size_t nset = r.u8();
    if (nset == 0 || nset > 32) throw FormatError("bad punct set size");
    std::array<int, 256> idx;
    idx.fill(-1);
    std::string set;
    for (size_t i = 0; i < nset; ++i) {
        const uint8_t c = r.u8();
        if (c == ' ' || is_alpha(c) || idx[c] >= 0) throw FormatError("bad punct set");
        idx[c] = int(i);
        set.push_back(char(c));
    }
    Bytes out;
    if (mode == kSide) {
        const uint64_t main_len = r.varint();
        if (main_len > r.remaining()) throw FormatError("bad punct main length");
        const uint8_t* main = r.take(size_t(main_len));
        BitReader br(r.pos(), r.end());
        out.reserve(size_t(main_len) + size_t(main_len) / 8);
        for (size_t i = 0; i < main_len; ++i) {
            out.push_back(main[i]);
            if (idx[main[i]] >= 0 && br.bit()) out.push_back(' ');
        }
        return out;
    }
    const TokenSet ts = TokenSet::read(r, punct_tokens(mode, nset));
    out.reserve(r.remaining() + r.remaining() / 8);
    while (!r.eof()) {
        const uint8_t b = r.u8();
        const int role = ts.role(b);
        if (role == TokenSet::kEscape) {
            const uint8_t lit = r.u8();
            if (!ts.reserved(lit)) throw FormatError("escape before a non-reserved byte");
            out.push_back(lit);
        } else if (role >= 0) {
            if (mode == kPair) {
                out.push_back(uint8_t(set[size_t(role)]));
                out.push_back(' ');
            } else {  // exc: EXC X -> bare X
                const uint8_t x = r.u8();
                if (idx[x] < 0) throw FormatError("punct exception not followed by a set byte");
                out.push_back(x);
            }
        } else if (mode == kExc && idx[b] >= 0) {
            out.push_back(b);
            out.push_back(' ');
        } else {
            out.push_back(b);
        }
    }
    return out;
}

}  // namespace hlab
