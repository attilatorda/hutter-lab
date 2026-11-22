// Sentence-boundary folding (stage id 0x03).
//
// A sentence terminator X (default ".") is very often followed by " " and an uppercase letter.
//
//   fold : "X " + uppercase letter L  ->  S_X + lowercase(L).  Anything else is left unchanged
//          (". t", "3.14", ".  T", ".\n" stay literal: the exception is implicit).   tokens {S_X...}
//   x    : "X " is always folded into S_X, and capitalisation of a following letter is implied;
//          a lowercase letter after "X " needs the explicit exception NOCAP.  tokens {S_X..., NOCAP}
//
// Must run *before* a case transform in a pipeline (it needs to see the uppercase letter).
// Purely syntactic, hence exact: abbreviations ("e.g. The"), initials and decimals need no rules.
//
// Header: <0x03> <version=1> <mode> <n> <n terminator bytes> <TokenSet> payload
// SPDX-License-Identifier: MIT
#include <array>

#include "transforms/tokens.hpp"
#include "transforms/transform.hpp"

namespace hlab {

namespace {

constexpr uint8_t kSentVersion = 1;
enum SentMode : uint8_t { kFold = 0, kX = 1 };
const char* kSentNames[] = {"fold", "x"};

int sent_tokens(uint8_t mode, size_t nterm) { return int(nterm) + (mode == kX ? 1 : 0); }

class SentenceTransform final : public Transform {
public:
    SentenceTransform(uint8_t mode, std::string terms) : mode_(mode), terms_(std::move(terms)) {
        if (terms_.empty() || terms_.size() > 16) throw std::invalid_argument("sent: 1..16 terminators");
        idx_.fill(-1);
        for (size_t i = 0; i < terms_.size(); ++i) {
            const uint8_t c = uint8_t(terms_[i]);
            if (c == ' ' || is_alpha(c) || idx_[c] >= 0) throw std::invalid_argument("sent: bad terminator set");
            idx_[c] = int(i);
        }
    }

    std::string spec() const override { return std::string("sent:") + kSentNames[mode_] + ":" + terms_; }

    Bytes encode(const Bytes& in) const override {
        const size_t n = in.size();
        Bytes out;
        out.reserve(n + 64);
        out.push_back(uint8_t(StageId::Sentence));
        out.push_back(kSentVersion);
        out.push_back(mode_);
        out.push_back(uint8_t(terms_.size()));
        out.insert(out.end(), terms_.begin(), terms_.end());
        const TokenSet ts = TokenSet::allocate(in, sent_tokens(mode_, terms_.size()), terms_ + " ");
        ts.write(out);
        const int nocap = int(terms_.size());

        size_t i = 0;
        while (i < n) {
            const uint8_t b = in[i];
            const int x = idx_[b];
            if (x >= 0 && i + 1 < n && in[i + 1] == ' ') {
                if (mode_ == kFold) {
                    if (i + 2 < n && is_upper(in[i + 2])) {
                        out.push_back(ts[x]);
                        out.push_back(to_lower(in[i + 2]));
                        i += 3;
                        continue;
                    }
                } else {
                    out.push_back(ts[x]);
                    i += 2;
                    if (i < n) {
                        if (is_upper(in[i])) {
                            out.push_back(to_lower(in[i]));
                            ++i;
                        } else if (is_lower(in[i])) {
                            out.push_back(ts[nocap]);
                            out.push_back(in[i]);
                            ++i;
                        }
                    }
                    continue;
                }
            }
            ts.emit(out, b);
            ++i;
        }
        return out;
    }

private:
    uint8_t mode_;
    std::string terms_;
    std::array<int, 256> idx_{};
};

}  // namespace

std::unique_ptr<Transform> make_sentence(const std::string& mode, const std::string& arg) {
    const std::string terms = arg.empty() ? std::string(".") : arg;
    for (uint8_t m = 0; m < 2; ++m)
        if (mode == kSentNames[m] || (mode.empty() && m == kFold)) return std::make_unique<SentenceTransform>(m, terms);
    throw std::invalid_argument("unknown sent mode: " + mode);
}

Bytes sentence_decode(Reader& r) {
    if (r.u8() != kSentVersion) throw FormatError("unsupported sentence transform version");
    const uint8_t mode = r.u8();
    if (mode > kX) throw FormatError("unknown sentence mode");
    const size_t nterm = r.u8();
    if (nterm == 0 || nterm > 16) throw FormatError("bad terminator count");
    std::string terms;
    std::array<bool, 256> seen{};
    for (size_t i = 0; i < nterm; ++i) {
        const uint8_t c = r.u8();
        if (c == ' ' || is_alpha(c) || seen[c]) throw FormatError("bad terminator set");
        seen[c] = true;
        terms.push_back(char(c));
    }
    const TokenSet ts = TokenSet::read(r, sent_tokens(mode, nterm));
    const int nocap = int(nterm);
    Bytes out;
    out.reserve(r.remaining() + r.remaining() / 16);
    while (!r.eof()) {
        const uint8_t b = r.u8();
        const int role = ts.role(b);
        if (role == TokenSet::kEscape) {
            const uint8_t lit = r.u8();
            if (!ts.reserved(lit)) throw FormatError("escape before a non-reserved byte");
            out.push_back(lit);
            continue;
        }
        if (role == TokenSet::kLiteral) {
            out.push_back(b);
            continue;
        }
        if (role == nocap) throw FormatError("NOCAP without preceding terminator");
        out.push_back(uint8_t(terms[size_t(role)]));
        out.push_back(' ');
        if (mode == kFold) {
            const uint8_t c = r.u8();
            if (!is_lower(c)) throw FormatError("sentence token not followed by a lowercase letter");
            out.push_back(to_upper(c));
        } else if (!r.eof()) {
            const uint8_t c = *r.pos();
            if (ts.role(c) == nocap) {
                r.u8();
                const uint8_t d = r.u8();
                if (!is_lower(d)) throw FormatError("NOCAP not followed by a lowercase letter");
                out.push_back(d);
            } else if (is_lower(c)) {
                r.u8();
                out.push_back(to_upper(c));
            }
        }
    }
    return out;
}

}  // namespace hlab
