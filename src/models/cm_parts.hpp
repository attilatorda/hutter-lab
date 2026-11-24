// Building blocks for bitwise context-mixing models.
//
//  * Counter  — adaptive probability with a hit count: p += (y - p) / (n + 1.5), n capped at a limit.
//               Fast adaptation for new contexts, near-stationary estimates for frequent ones.
//  * stretch / squash — logit and logistic functions; mixing happens in the logit domain.
//  * Mixer    — online logistic regression (one weight vector per selectable context):
//               p = squash(sum_i w_i * stretch(p_i)),  w_i += lr * (y - p) * stretch(p_i).
//               This minimises coding cost directly (the gradient of -log p w.r.t. w).
//  * APM/SSE  — secondary estimation: maps (context, quantised stretch(p)) to a refined probability
//               by interpolating between 33 adaptive buckets.
//
// The overall design follows the published PAQ/lpaq architecture (M. Mahoney); the code is original.
// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace hlab::cm {

// ---- adaptive counter (state packed into 32 bits: p in [31:10] (22 bits), n in [9:0]) -------
struct Counter {
    static constexpr uint32_t kInit = (uint32_t(1) << 21) << 10;  // p = 0.5, n = 0

    static int p16(uint32_t s) { return int(s >> 16); }

    static const std::array<int32_t, 1024>& recip() {
        static const std::array<int32_t, 1024> t = [] {
            std::array<int32_t, 1024> r{};
            for (int n = 0; n < 1024; ++n) r[size_t(n)] = int32_t(65536.0 / (n + 1.5));
            return r;
        }();
        return t;
    }

    static void update(uint32_t& s, int bit, int limit) {
        const int n = int(s & 1023);
        const int32_t p = int32_t(s >> 10);
        const int32_t target = bit ? (1 << 22) - 1 : 0;
        const int32_t np = p + int32_t((int64_t(target - p) * recip()[size_t(n)]) >> 16);
        s = (uint32_t(np) << 10) | uint32_t(n < limit ? n + 1 : limit);
    }
};

// ---- platform-independent exp and log ------------------------------------------------------
// std::exp / std::log differ in the last bit between C libraries (MinGW-w64/UCRT vs glibc), and the
// mixer learns from the unrounded squash value, so an archive made on one platform failed to decode
// on the other. These use only IEEE basic operations plus floor/ldexp/frexp, which are exact
// everywhere (assumes no FMA contraction: -ffp-contract=off, the GCC default with -std=c++20).
constexpr double kLn2 = 0.693147180559945309417232121458;
constexpr std::array<double, 15> kInvFact = [] {
    std::array<double, 15> c{};
    double f = 1.0;
    for (int n = 0; n < 15; ++n) {
        if (n > 0) f *= double(n);
        c[size_t(n)] = 1.0 / f;
    }
    return c;
}();
inline double det_exp(double x) {
    if (x > 700.0) x = 700.0;
    if (x < -700.0) x = -700.0;
    const double k = std::floor(x * (1.0 / kLn2) + 0.5);
    const double r = x - k * kLn2;
    double sum = kInvFact[14];
    for (int n = 13; n >= 0; --n) sum = sum * r + kInvFact[size_t(n)];
    return std::ldexp(sum, int(k));
}
inline double det_log(double y) {
    int e = 0;
    const double m = std::frexp(y, &e);
    const double s = (m - 1.0) / (m + 1.0), s2 = s * s;
    double term = s, sum = 0.0;
    for (int n = 1; n <= 41; n += 2) {
        sum += term / double(n);
        term *= s2;
    }
    return 2.0 * sum + double(e) * kLn2;
}

// ---- logistic helpers ----------------------------------------------------------------------
inline const std::array<float, 4096>& stretch_table() {
    static const std::array<float, 4096> t = [] {
        std::array<float, 4096> r{};
        for (int i = 0; i < 4096; ++i) {
            const double p = (i + 0.5) / 4096.0;
            r[size_t(i)] = float(det_log(p / (1.0 - p)));
        }
        return r;
    }();
    return t;
}
// p16 in [0, 65535] -> logit
inline float stretch(int p16) { return stretch_table()[size_t(p16 >> 4)]; }
inline float squashf(float x) {
    if (x > 20.f) x = 20.f;
    if (x < -20.f) x = -20.f;
    return float(1.0 / (1.0 + det_exp(-double(x))));
}
inline int squash16(float x) {
    int p = int(squashf(x) * 65536.0f);
    return p < 1 ? 1 : p > 65535 ? 65535 : p;
}

// ---- mixer ---------------------------------------------------------------------------------
class Mixer {
public:
    Mixer(int ninputs, int ncontexts, float lr, float w0)
        : n_(ninputs), w_(size_t(ninputs) * size_t(ncontexts), w0), x_(size_t(ninputs), 0.f), lr_(lr) {}

    void add(float x) { x_[size_t(nx_++)] = x; }
    void set_context(int c) { ctx_ = c; }

    int p() {
        const float* w = &w_[size_t(ctx_) * size_t(n_)];
        float dot = 0.f;
        for (int i = 0; i < nx_; ++i) dot += w[i] * x_[size_t(i)];
        pr_ = squashf(dot);
        int p = int(pr_ * 65536.0f);
        return p < 1 ? 1 : p > 65535 ? 65535 : p;
    }

    void update(int bit) {
        float* w = &w_[size_t(ctx_) * size_t(n_)];
        const float err = (float(bit) - pr_) * lr_;
        for (int i = 0; i < nx_; ++i) w[i] += err * x_[size_t(i)];
        nx_ = 0;
    }

private:
    int n_;
    std::vector<float> w_;
    std::vector<float> x_;
    int nx_ = 0;
    int ctx_ = 0;
    float pr_ = 0.5f;
    float lr_;
};

// ---- APM / SSE -----------------------------------------------------------------------------
class APM {
public:
    APM(int ncontexts, int rate) : t_(size_t(ncontexts) * 33), rate_(rate) {
        for (int c = 0; c < ncontexts; ++c)
            for (int j = 0; j < 33; ++j) t_[size_t(c) * 33 + size_t(j)] = uint16_t(squash16((j - 16) / 2.0f) - 1);
    }
    int p(int p16, int ctx) {
        float s = stretch(p16);
        if (s > 7.999f) s = 7.999f;
        if (s < -7.999f) s = -7.999f;
        const float pos = (s + 8.0f) * 2.0f;
        const int lo = int(pos);
        const float w = pos - float(lo);
        const size_t base = size_t(ctx) * 33 + size_t(lo);
        idx_ = base + (w > 0.5f ? 1 : 0);
        const int p = int(float(t_[base]) * (1.0f - w) + float(t_[base + 1]) * w);
        return p < 1 ? 1 : p > 65535 ? 65535 : p;
    }
    void update(int bit) {
        const int target = bit ? 65535 : 0;
        int v = t_[idx_];
        v += (target - v) >> rate_;
        t_[idx_] = uint16_t(v);
    }

private:
    std::vector<uint16_t> t_;
    size_t idx_ = 0;
    int rate_;
};

inline uint32_t hash32(uint64_t x, uint32_t salt) {
    x ^= uint64_t(salt) * 0x9E3779B97F4A7C15ull;
    x *= 0xD6E8FEB86659FD93ull;
    x ^= x >> 32;
    x *= 0xD6E8FEB86659FD93ull;
    x ^= x >> 29;
    return uint32_t(x);
}

}  // namespace hlab::cm
