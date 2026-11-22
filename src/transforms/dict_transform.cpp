// Word-dictionary substitution (stage id 0x04).
//
// Frequent words (maximal runs of ASCII letters) are replaced by 2-byte codes  P_i b  where P_i is
// one of ceil(N/256) reserved prefix tokens and b is a raw byte, giving word index i*256+b.
// The dictionary (selected words, '\n'-separated) is stored in the header, so its cost is counted.
//
// Selection: estimated saving of word w with length L and frequency f is  f*(L-2) - (L+1);
// the N words with the largest positive saving are chosen.
// Ordering (which affects how byte-context models see the codes):
//   freq  : codes in decreasing order of saving (frequent words share the first prefixes)
//   alpha : selected words sorted alphabetically (words sharing initial letters share a prefix)
//   rev   : sorted by reversed spelling (words sharing a suffix, e.g. -tion, -ing, share a prefix)
//
// Header: <0x04> <version=1> <mode> <varint N> <TokenSet with ceil(N/256) tokens>
//         <N words, each followed by '\n'>  payload
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <string_view>
#include <unordered_map>

#include "transforms/tokens.hpp"
#include "transforms/transform.hpp"

namespace hlab {

namespace {

constexpr uint8_t kDictVersion = 1;
enum DictMode : uint8_t { kFreq = 0, kAlpha = 1, kRev = 2 };
const char* kDictNames[] = {"freq", "alpha", "rev"};
constexpr size_t kMaxWords = 255 * 256;

class DictTransform final : public Transform {
public:
    DictTransform(uint8_t mode, size_t n) : mode_(mode), n_(n) {
        if (n_ == 0 || n_ > kMaxWords) throw std::invalid_argument("dict: size must be 1..65280");
    }

    std::string spec() const override { return std::string("dict:") + kDictNames[mode_] + ":" + std::to_string(n_); }

    Bytes encode(const Bytes& in) const override {
        const size_t n = in.size();
        std::unordered_map<std::string_view, uint64_t> freq;
        const char* base = reinterpret_cast<const char*>(in.data());
        for (size_t i = 0; i < n;) {
            if (!is_alpha(in[i])) {
                ++i;
                continue;
            }
            size_t j = i;
            while (j < n && is_alpha(in[j])) ++j;
            if (j - i >= 3 && j - i <= 64) ++freq[std::string_view(base + i, j - i)];
            i = j;
        }
        struct Cand {
            std::string_view w;
            int64_t saving;
        };
        std::vector<Cand> cands;
        for (const auto& [w, f] : freq) {
            const int64_t L = int64_t(w.size());
            const int64_t s = int64_t(f) * (L - 2) - (L + 1);
            if (s > 0) cands.push_back({w, s});
        }
        std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
            return a.saving != b.saving ? a.saving > b.saving : a.w < b.w;
        });
        if (cands.size() > n_) cands.resize(n_);
        std::vector<std::string_view> words;
        for (const auto& c : cands) words.push_back(c.w);
        if (mode_ == kAlpha) std::sort(words.begin(), words.end());
        if (mode_ == kRev)
            std::sort(words.begin(), words.end(), [](std::string_view a, std::string_view b) {
                return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(), b.rend());
            });

        const size_t nw = words.size();
        const int nprefix = int((nw + 255) / 256);
        std::unordered_map<std::string_view, uint32_t> index;
        index.reserve(nw * 2);
        for (size_t k = 0; k < nw; ++k) index.emplace(words[k], uint32_t(k));

        Bytes out;
        out.reserve(n + 64);
        out.push_back(uint8_t(StageId::Dict));
        out.push_back(kDictVersion);
        out.push_back(mode_);
        put_varint(out, nw);
        const TokenSet ts = TokenSet::allocate(in, nprefix);
        ts.write(out);
        for (auto w : words) {
            out.insert(out.end(), w.begin(), w.end());
            out.push_back('\n');
        }
        for (size_t i = 0; i < n;) {
            if (!is_alpha(in[i])) {
                ts.emit(out, in[i]);
                ++i;
                continue;
            }
            size_t j = i;
            while (j < n && is_alpha(in[j])) ++j;
            auto it = nw ? index.find(std::string_view(base + i, j - i)) : index.end();
            if (it != index.end()) {
                out.push_back(ts[int(it->second >> 8)]);
                out.push_back(uint8_t(it->second & 0xff));
            } else {
                out.insert(out.end(), in.begin() + ptrdiff_t(i), in.begin() + ptrdiff_t(j));
            }
            i = j;
        }
        return out;
    }

private:
    uint8_t mode_;
    size_t n_;
};

}  // namespace

std::unique_ptr<Transform> make_dict(const std::string& mode, const std::string& arg) {
    const size_t n = arg.empty() ? 4096 : size_t(std::stoul(arg));
    for (uint8_t m = 0; m < 3; ++m)
        if (mode == kDictNames[m] || (mode.empty() && m == kFreq)) return std::make_unique<DictTransform>(m, n);
    throw std::invalid_argument("unknown dict mode: " + mode);
}

Bytes dict_decode(Reader& r) {
    if (r.u8() != kDictVersion) throw FormatError("unsupported dict transform version");
    const uint8_t mode = r.u8();
    if (mode > kRev) throw FormatError("unknown dict mode");
    const uint64_t nw = r.varint();
    if (nw > kMaxWords || nw > r.remaining()) throw FormatError("bad dictionary size");
    const int nprefix = int((nw + 255) / 256);
    const TokenSet ts = TokenSet::read(r, nprefix);
    std::vector<std::pair<const uint8_t*, size_t>> words;
    words.reserve(size_t(nw));
    for (uint64_t k = 0; k < nw; ++k) {
        const uint8_t* start = r.pos();
        size_t len = 0;
        while (true) {
            const uint8_t c = r.u8();
            if (c == '\n') break;
            if (!is_alpha(c)) throw FormatError("bad dictionary word");
            ++len;
        }
        if (len == 0) throw FormatError("empty dictionary word");
        words.emplace_back(start, len);
    }
    Bytes out;
    out.reserve(r.remaining() * 2);
    while (!r.eof()) {
        const uint8_t b = r.u8();
        const int role = ts.role(b);
        if (role == TokenSet::kLiteral) {
            out.push_back(b);
        } else if (role == TokenSet::kEscape) {
            const uint8_t lit = r.u8();
            if (!ts.reserved(lit)) throw FormatError("escape before a non-reserved byte");
            out.push_back(lit);
        } else {
            const size_t k = size_t(role) * 256 + r.u8();
            if (k >= words.size()) throw FormatError("dictionary index out of range");
            out.insert(out.end(), words[k].first, words[k].first + words[k].second);
        }
    }
    return out;
}

}  // namespace hlab
