// Newline + indentation folding (stage id 0x05).
//
//   nl : "\n" followed by a maximal run of exactly k spaces -> token NL_k, for the (up to 8) most
//        frequent indentation depths k (learned; stored in the header). Targets the XML structure
//        of enwik ("\n    <title>", "\n      <id>").                     tokens {NL_k ...}
//
// Header: <0x05> <version=1> <mode=0> <m> <m depth bytes> <TokenSet> payload
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <array>

#include "transforms/tokens.hpp"
#include "transforms/transform.hpp"

namespace hlab {

namespace {

constexpr uint8_t kSpaceVersion = 1;
constexpr int kMaxDepth = 255;

class SpaceTransform final : public Transform {
public:
    explicit SpaceTransform(int m) : m_(m) {
        if (m_ < 1 || m_ > 8) throw std::invalid_argument("space:nl count must be 1..8");
    }
    std::string spec() const override { return "space:nl:" + std::to_string(m_); }

    Bytes encode(const Bytes& in) const override {
        const size_t n = in.size();
        std::array<uint64_t, kMaxDepth + 1> cnt{};
        for (size_t i = 0; i < n; ++i) {
            if (in[i] != '\n') continue;
            size_t k = 0;
            while (i + 1 + k < n && in[i + 1 + k] == ' ' && k < kMaxDepth) ++k;
            if (k >= 1 && (i + 1 + k >= n || in[i + 1 + k] != ' ')) ++cnt[k];
        }
        std::vector<int> depths;
        for (int k = 1; k <= kMaxDepth; ++k)
            if (cnt[size_t(k)] >= 16) depths.push_back(k);
        std::sort(depths.begin(), depths.end(), [&](int a, int b) { return cnt[size_t(a)] > cnt[size_t(b)]; });
        if (int(depths.size()) > m_) depths.resize(size_t(m_));
        std::array<int, kMaxDepth + 1> tok_of{};
        tok_of.fill(-1);
        for (size_t t = 0; t < depths.size(); ++t) tok_of[size_t(depths[t])] = int(t);

        Bytes out;
        out.reserve(n + 64);
        out.push_back(uint8_t(StageId::Space));
        out.push_back(kSpaceVersion);
        out.push_back(0);
        out.push_back(uint8_t(depths.size()));
        for (int d : depths) out.push_back(uint8_t(d));
        const TokenSet ts = TokenSet::allocate(in, int(depths.size()), "\n ");
        ts.write(out);
        for (size_t i = 0; i < n; ++i) {
            if (in[i] == '\n') {
                size_t k = 0;
                while (i + 1 + k < n && in[i + 1 + k] == ' ' && k < kMaxDepth) ++k;
                const bool maximal = i + 1 + k >= n || in[i + 1 + k] != ' ';
                if (k >= 1 && maximal && tok_of[k] >= 0) {
                    out.push_back(ts[tok_of[k]]);
                    i += k;
                    continue;
                }
            }
            ts.emit(out, in[i]);
        }
        return out;
    }

private:
    int m_;
};

}  // namespace

std::unique_ptr<Transform> make_space(const std::string& mode, const std::string& arg) {
    if (mode != "nl" && !mode.empty()) throw std::invalid_argument("unknown space mode: " + mode);
    return std::make_unique<SpaceTransform>(arg.empty() ? 8 : std::stoi(arg));
}

Bytes space_decode(Reader& r) {
    if (r.u8() != kSpaceVersion) throw FormatError("unsupported space transform version");
    if (r.u8() != 0) throw FormatError("unknown space mode");
    const int m = r.u8();
    if (m > 8) throw FormatError("bad depth count");
    std::vector<int> depths;
    for (int t = 0; t < m; ++t) {
        const int d = r.u8();
        if (d == 0) throw FormatError("bad depth");
        depths.push_back(d);
    }
    const TokenSet ts = TokenSet::read(r, m);
    Bytes out;
    out.reserve(r.remaining() + r.remaining() / 4);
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
            out.push_back('\n');
            out.insert(out.end(), size_t(depths[size_t(role)]), uint8_t(' '));
        }
    }
    return out;
}

}  // namespace hlab
