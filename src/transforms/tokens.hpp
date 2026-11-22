// Special-token allocation for reversible transforms.
//
// A transform that needs k special symbols (markers) reserves k byte values. It prefers byte
// values that never occur in its input (enwik9 has ~40 such values), so no escaping is needed.
// If fewer than k unused values exist, the least-frequent values are taken and one more value is
// reserved as an ESCAPE: every literal occurrence of a reserved byte is written as ESC + byte.
//
// Serialized form:  <flags: bit0 = has escape> <k token bytes> [<escape byte>]
//
// Letters and digits are never reserved (the case transforms rely on tokens being non-letters),
// and callers can exclude further bytes (e.g. the punctuation characters they reinterpret).
//
// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "core/common.hpp"

namespace hlab {

class TokenSet {
public:
    static constexpr int kLiteral = -1;
    static constexpr int kEscape = -2;

    static TokenSet allocate(const Bytes& in, int k, const std::string& exclude = "") {
        std::array<uint64_t, 256> freq{};
        for (uint8_t b : in) ++freq[b];
        std::vector<int> cand;
        for (int b = 0; b < 256; ++b) {
            if ((b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z')) continue;
            if (exclude.find(char(b)) != std::string::npos) continue;
            cand.push_back(b);
        }
        // Stable preference among equally-frequent bytes: control bytes first (excluding TAB/LF/CR),
        // then bytes that are invalid in UTF-8, then everything else.
        auto pref = [](int b) {
            if (b >= 1 && b < 32 && b != 9 && b != 10 && b != 13) return 0;
            if (b == 0x7f || b >= 0xf5 || b == 0xc0 || b == 0xc1) return 1;
            if (b == 0) return 2;
            return 3;
        };
        std::stable_sort(cand.begin(), cand.end(), [&](int a, int b) {
            if (freq[a] != freq[b]) return freq[a] < freq[b];
            if (pref(a) != pref(b)) return pref(a) < pref(b);
            return a < b;
        });
        if (int(cand.size()) < k + 1) throw std::invalid_argument("too many tokens requested");
        TokenSet t;
        uint64_t used = 0;
        for (int i = 0; i < k; ++i) {
            t.tok_.push_back(uint8_t(cand[i]));
            used += freq[cand[i]];
        }
        if (used > 0) {
            t.has_esc_ = true;
            t.esc_ = uint8_t(cand[k]);
        }
        t.build_roles();
        return t;
    }

    static TokenSet read(Reader& r, int k) {
        TokenSet t;
        uint8_t flags = r.u8();
        if (flags > 1) throw FormatError("bad token flags");
        for (int i = 0; i < k; ++i) t.tok_.push_back(r.u8());
        t.has_esc_ = flags & 1;
        if (t.has_esc_) t.esc_ = r.u8();
        std::array<bool, 256> seen{};
        auto check = [&](uint8_t b) {
            if (is_reserved_forbidden(b) || seen[b]) throw FormatError("invalid token byte");
            seen[b] = true;
        };
        for (uint8_t b : t.tok_) check(b);
        if (t.has_esc_) check(t.esc_);
        t.build_roles();
        return t;
    }

    void write(Bytes& out) const {
        out.push_back(has_esc_ ? 1 : 0);
        out.insert(out.end(), tok_.begin(), tok_.end());
        if (has_esc_) out.push_back(esc_);
    }

    uint8_t operator[](int i) const { return tok_[size_t(i)]; }
    int role(uint8_t b) const { return role_[b]; }
    bool has_escape() const { return has_esc_; }
    uint8_t escape() const { return esc_; }
    // True if `b` is one of the reserved bytes (a token or the escape).
    bool reserved(uint8_t b) const { return role_[b] != kLiteral; }

    // Appends a literal byte, escaping it if it collides with a reserved value.
    void emit(Bytes& out, uint8_t b) const {
        if (role_[b] != kLiteral) out.push_back(esc_);
        out.push_back(b);
    }

    // Number of header bytes this token set costs.
    size_t header_size() const { return 1 + tok_.size() + (has_esc_ ? 1 : 0); }

private:
    static bool is_reserved_forbidden(uint8_t b) {
        return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
    }
    void build_roles() {
        role_.fill(kLiteral);
        for (size_t i = 0; i < tok_.size(); ++i) role_[tok_[i]] = int(i);
        if (has_esc_) role_[esc_] = kEscape;
    }

    std::vector<uint8_t> tok_;
    bool has_esc_ = false;
    uint8_t esc_ = 0;
    std::array<int, 256> role_{};
};

}  // namespace hlab
