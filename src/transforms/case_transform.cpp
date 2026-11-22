// Capitalization transforms (stage id 0x01).
//
// Idea: represent an uppercase ASCII letter as a marker followed by its lowercase form, so that
// "The" and "the" share the same letter sequence. Variants explore different marker grammars:
//
//   char  : every uppercase letter X  ->  UP x                      tokens {UP}
//   dbl   : like char, but an all-caps word (len>=2) -> UP UP word   tokens {UP}
//           (the user's original "two consecutive markers" idea; unambiguous because a
//            per-letter UP is always followed by a letter, never by another UP)
//   word  : all-caps word (len>=2) -> ALL word; otherwise per-letter UP          tokens {UP, ALL}
//   span  : a run of consecutive all-caps words (first has len>=2) -> ON words OFF
//           (words may be separated by any non-letters); otherwise per-letter UP  tokens {UP, ON, OFF}
//   pred  : like word, but in "capital-expected" contexts the meaning of the first-letter marker is
//           inverted: an unmarked first letter is uppercase, NOCAP marks a lowercase first letter.
//           The context is the k bytes preceding the word; the set of capital-expected contexts is
//           learned by the encoder (contexts where capitalised words outnumber lowercase ones by
//           more than the header cost) and stored in the header.     tokens {UP, ALL, NOCAP}
//
// A "word" is a maximal run of ASCII letters. Non-ASCII bytes are never changed.
//
// Header: <0x01> <version=1> <mode> [pred: <k> <varint count> <count * k context bytes>] <TokenSet>
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "transforms/tokens.hpp"
#include "transforms/transform.hpp"

namespace hlab {

namespace {

constexpr uint8_t kCaseVersion = 1;
enum CaseMode : uint8_t { kChar = 0, kDbl = 1, kWord = 2, kSpan = 3, kPred = 4 };
const char* kModeNames[] = {"char", "dbl", "word", "span", "pred"};

int token_count(uint8_t mode) {
    switch (mode) {
        case kChar: return 1;
        case kDbl: return 1;
        case kWord: return 2;
        case kSpan: return 3;
        case kPred: return 3;
    }
    throw FormatError("unknown case mode");
}

// Token indices
constexpr int UP = 0;
constexpr int ALL = 1;   // word, pred
constexpr int ON = 1;    // span
constexpr int OFF = 2;   // span
constexpr int NOCAP = 2; // pred

inline uint32_t context_key(const uint8_t* data, size_t pos, int k) {
    uint32_t key = 0;
    for (int d = 1; d <= k; ++d) key |= uint32_t(pos >= size_t(d) ? data[pos - d] : 0) << (8 * (d - 1));
    return key;
}

class CaseTransform final : public Transform {
public:
    CaseTransform(uint8_t mode, int order) : mode_(mode), order_(order) {}

    std::string spec() const override {
        std::string s = std::string("case:") + kModeNames[mode_];
        if (mode_ == kPred) s += ":" + std::to_string(order_);
        return s;
    }

    Bytes encode(const Bytes& in) const override {
        const size_t n = in.size();
        Bytes out;
        out.reserve(n + n / 16 + 64);
        out.push_back(uint8_t(StageId::Case));
        out.push_back(kCaseVersion);
        out.push_back(mode_);

        std::unordered_set<uint32_t> pset;
        if (mode_ == kPred) {
            pset = learn_contexts(in);
            std::vector<uint32_t> sorted(pset.begin(), pset.end());
            std::sort(sorted.begin(), sorted.end());
            out.push_back(uint8_t(order_));
            put_varint(out, sorted.size());
            for (uint32_t key : sorted)
                for (int d = 0; d < order_; ++d) out.push_back(uint8_t(key >> (8 * d)));
        }
        const TokenSet ts = TokenSet::allocate(in, token_count(mode_));
        ts.write(out);

        auto lower_run = [&](size_t a, size_t b) {
            for (size_t q = a; q < b; ++q) out.push_back(to_lower(in[q]));
        };
        auto per_char = [&](size_t a, size_t b) {
            for (size_t q = a; q < b; ++q) {
                if (is_upper(in[q])) {
                    out.push_back(ts[UP]);
                    out.push_back(to_lower(in[q]));
                } else {
                    out.push_back(in[q]);
                }
            }
        };

        bool in_span = false;
        size_t i = 0;
        while (i < n) {
            const uint8_t b = in[i];
            if (!is_alpha(b)) {
                ts.emit(out, b);
                ++i;
                continue;
            }
            size_t j = i;
            size_t nup = 0;
            while (j < n && is_alpha(in[j])) nup += is_upper(in[j++]);
            const size_t len = j - i;
            const bool allcaps = len >= 2 && nup == len;

            switch (mode_) {
                case kChar:
                    per_char(i, j);
                    break;
                case kDbl:
                    if (allcaps) {
                        out.push_back(ts[UP]);
                        out.push_back(ts[UP]);
                        lower_run(i, j);
                    } else {
                        per_char(i, j);
                    }
                    break;
                case kWord:
                    if (allcaps) {
                        out.push_back(ts[ALL]);
                        lower_run(i, j);
                    } else {
                        per_char(i, j);
                    }
                    break;
                case kSpan: {
                    if (in_span) {
                        lower_run(i, j);  // guaranteed all-uppercase by the look-ahead below
                    } else if (allcaps) {
                        out.push_back(ts[ON]);
                        in_span = true;
                        lower_run(i, j);
                    } else {
                        per_char(i, j);
                    }
                    if (in_span) {
                        size_t k = j;
                        while (k < n && !is_alpha(in[k])) ++k;
                        bool next_all_upper = k < n;
                        for (size_t m = k; m < n && is_alpha(in[m]); ++m)
                            if (!is_upper(in[m])) {
                                next_all_upper = false;
                                break;
                            }
                        if (!next_all_upper) {
                            out.push_back(ts[OFF]);
                            in_span = false;
                        }
                    }
                    break;
                }
                case kPred: {
                    if (allcaps) {
                        out.push_back(ts[ALL]);
                        lower_run(i, j);
                        break;
                    }
                    const bool expect_cap = pset.count(context_key(in.data(), i, order_)) != 0;
                    const uint8_t f = in[i];
                    if (expect_cap) {
                        if (is_upper(f)) {
                            out.push_back(to_lower(f));
                        } else {
                            out.push_back(ts[NOCAP]);
                            out.push_back(f);
                        }
                    } else {
                        per_char(i, i + 1);
                    }
                    per_char(i + 1, j);
                    break;
                }
            }
            i = j;
        }
        return out;
    }

private:
    // Learns the set of contexts in which a capitalised first letter is the better default.
    std::unordered_set<uint32_t> learn_contexts(const Bytes& in) const {
        struct Count {
            uint32_t cap = 0, low = 0;
        };
        std::unordered_map<uint32_t, Count> counts;
        const size_t n = in.size();
        size_t i = 0;
        while (i < n) {
            if (!is_alpha(in[i])) {
                ++i;
                continue;
            }
            size_t j = i, nup = 0;
            while (j < n && is_alpha(in[j])) nup += is_upper(in[j++]);
            const bool allcaps = (j - i) >= 2 && nup == j - i;
            if (!allcaps) {
                Count& c = counts[context_key(in.data(), i, order_)];
                if (is_upper(in[i]))
                    ++c.cap;
                else
                    ++c.low;
            }
            i = j;
        }
        std::unordered_set<uint32_t> set;
        // Selecting a context saves (cap - low) marker symbols and costs `order_` header bytes.
        for (const auto& [key, c] : counts)
            if (int64_t(c.cap) - int64_t(c.low) > order_ + 1) set.insert(key);
        return set;
    }

    uint8_t mode_;
    int order_;
};

}  // namespace

std::unique_ptr<Transform> make_case(const std::string& mode, const std::string& arg) {
    for (uint8_t m = 0; m < 5; ++m) {
        if (mode == kModeNames[m] || (mode.empty() && m == kWord)) {
            int order = 2;
            if (m == kPred && !arg.empty()) order = std::stoi(arg);
            if (order < 1 || order > 3) throw std::invalid_argument("case:pred order must be 1..3");
            return std::make_unique<CaseTransform>(m, order);
        }
    }
    throw std::invalid_argument("unknown case mode: " + mode);
}

Bytes case_decode(Reader& r) {
    if (r.u8() != kCaseVersion) throw FormatError("unsupported case transform version");
    const uint8_t mode = r.u8();
    const int ntok = token_count(mode);
    int order = 0;
    std::unordered_set<uint32_t> pset;
    if (mode == kPred) {
        order = r.u8();
        if (order < 1 || order > 3) throw FormatError("bad case:pred order");
        const uint64_t count = r.varint();
        if (count > r.remaining()) throw FormatError("bad context count");
        for (uint64_t c = 0; c < count; ++c) {
            uint32_t key = 0;
            for (int d = 0; d < order; ++d) key |= uint32_t(r.u8()) << (8 * d);
            pset.insert(key);
        }
    }
    const TokenSet ts = TokenSet::read(r, ntok);

    Bytes out;
    out.reserve(r.remaining() + r.remaining() / 8);
    bool in_all = false;   // word/dbl/pred: uppercase the current letter run
    bool in_span = false;  // span: uppercase all letters until OFF

    auto next_lower = [&]() {
        const uint8_t c = r.u8();
        if (!is_lower(c)) throw FormatError("case marker not followed by a lowercase letter");
        return c;
    };

    while (!r.eof()) {
        const uint8_t b = r.u8();
        if (in_all) {
            if (is_lower(b)) {
                out.push_back(to_upper(b));
                continue;
            }
            in_all = false;
        }
        const int role = ts.role(b);
        if (role == TokenSet::kEscape) {
            const uint8_t lit = r.u8();
            if (!ts.reserved(lit)) throw FormatError("escape before a non-reserved byte");
            out.push_back(lit);
            continue;
        }
        if (role == UP) {
            if (mode == kDbl && !r.eof() && ts.role(*r.pos()) == UP) {
                r.u8();
                in_all = true;
                continue;
            }
            out.push_back(to_upper(next_lower()));
            continue;
        }
        if (role >= 1) {
            if (mode == kWord || mode == kPred) {
                if (role == ALL) {
                    in_all = true;
                    continue;
                }
                if (mode == kPred && role == NOCAP) {
                    out.push_back(next_lower());
                    continue;
                }
            } else if (mode == kSpan) {
                if (role == ON) {
                    in_span = true;
                    continue;
                }
                if (role == OFF) {
                    in_span = false;
                    continue;
                }
            }
            throw FormatError("unexpected case token");
        }
        if (is_upper(b)) throw FormatError("uppercase literal in case-transformed stream");
        if (is_lower(b)) {
            if (in_span) {
                out.push_back(to_upper(b));
                continue;
            }
            if (mode == kPred) {
                const bool word_start = out.empty() || !is_alpha(out.back());
                if (word_start && pset.count(context_key(out.data(), out.size(), order)) != 0) {
                    out.push_back(to_upper(b));
                    continue;
                }
            }
        }
        out.push_back(b);
    }
    return out;
}

}  // namespace hlab
