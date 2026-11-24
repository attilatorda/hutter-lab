// hlab — command-line driver for hutter-lab experiments.
//
//   hlab encode <pipeline-spec> <in> <out>       reversible transform pipeline
//   hlab decode <in> <out>                       inverse (self-describing)
//   hlab compress <codec> <in> <out>             entropy coding back end
//   hlab decompress <in> <out>
//   hlab pack <pipeline-spec> <codec> <in> <archive>   one-step compressor (transforms + codec)
//   hlab unpack <archive> <out>                       one-step decompressor (no options needed)
//   hlab bench <pipeline-spec|none> <codec|none> <in>
//        full round trip in memory, verified byte-for-byte; prints one JSON object
//   hlab stats <in>                              dataset statistics (entropies, case/punct counts)
//   hlab costmap <bits> <flags> <in> <out.f32>   per-byte model cost (float32 bits) under hcm
//   hlab version
// SPDX-License-Identifier: MIT
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "compressors/codec.hpp"
#include "core/common.hpp"
#include "transforms/transform.hpp"

using namespace hlab;

namespace {

constexpr const char* kVersion = "hlab 0.2.1";

std::string json_escape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"' || c == '\\') {
            r += '\\';
            r += c;
        } else if (uint8_t(c) < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04x", unsigned(uint8_t(c)));
            r += buf;
        } else {
            r += c;
        }
    }
    return r;
}

int cmd_bench(const std::string& tspec, const std::string& codec, const std::string& path) {
    const Bytes in = read_file(path);
    const bool use_t = !(tspec.empty() || tspec == "none");
    const bool use_c = !(codec.empty() || codec == "none");

    double t0 = now_seconds();
    const Bytes tr = use_t ? pipeline_encode(tspec, in) : in;
    double t1 = now_seconds();
    const Bytes comp = use_c ? codec_compress(codec, tr) : tr;
    double t2 = now_seconds();
    const Bytes dec = use_c ? codec_decompress(comp) : comp;
    double t3 = now_seconds();
    const Bytes back = use_t ? pipeline_decode(dec) : dec;
    double t4 = now_seconds();
    const bool ok = back == in && dec == tr;

    std::printf(
        "{\"tool\":\"%s\",\"input\":\"%s\",\"transform\":\"%s\",\"codec\":\"%s\",\"original_bytes\":%zu,"
        "\"transformed_bytes\":%zu,\"compressed_bytes\":%zu,\"t_transform_s\":%.4f,\"t_compress_s\":%.4f,"
        "\"t_decompress_s\":%.4f,\"t_inverse_s\":%.4f,\"roundtrip_verified\":%s,\"peak_memory_bytes\":%llu}\n",
        kVersion, json_escape(path).c_str(), json_escape(use_t ? tspec : "none").c_str(),
        json_escape(use_c ? codec : "none").c_str(), in.size(), tr.size(), comp.size(), t1 - t0, t2 - t1, t3 - t2,
        t4 - t3, ok ? "true" : "false", (unsigned long long)peak_memory_bytes());
    return ok ? 0 : 3;
}

double entropy_of(const std::vector<uint64_t>& counts) {
    uint64_t total = 0;
    for (auto c : counts) total += c;
    double h = 0;
    for (auto c : counts)
        if (c) h -= double(c) * std::log2(double(c) / double(total));
    return h;  // total bits
}

int cmd_stats(const std::string& path) {
    const Bytes in = read_file(path);
    const size_t n = in.size();
    std::vector<uint64_t> f0(256, 0);
    for (uint8_t b : in) ++f0[b];
    // Conditional entropies H(X | previous k bytes) for k = 1, 2 (empirical, i.e. a lower bound
    // for a static model that ignores the cost of describing the model).
    double h1 = 0, h2 = 0;
    {
        std::vector<uint64_t> f1(65536, 0);
        for (size_t i = 1; i < n; ++i) ++f1[size_t(in[i - 1]) << 8 | in[i]];
        for (int c = 0; c < 256; ++c) h1 += entropy_of(std::vector<uint64_t>(f1.begin() + c * 256, f1.begin() + c * 256 + 256));
        std::vector<uint64_t> flat(size_t(1) << 24, 0);
        for (size_t i = 2; i < n; ++i) ++flat[size_t(in[i - 2]) << 16 | size_t(in[i - 1]) << 8 | in[i]];
        for (size_t c = 0; c < 65536; ++c) {
            uint64_t tot = 0;
            for (size_t s = 0; s < 256; ++s) tot += flat[c * 256 + s];
            if (!tot) continue;
            for (size_t s = 0; s < 256; ++s)
                if (flat[c * 256 + s]) h2 -= double(flat[c * 256 + s]) * std::log2(double(flat[c * 256 + s]) / double(tot));
        }
    }
    uint64_t upper = 0, words = 0, w_lower = 0, w_cap = 0, w_all = 0, w_mixed = 0, w_single_upper = 0;
    for (size_t i = 0; i < n;) {
        if (!is_alpha(in[i])) {
            ++i;
            continue;
        }
        size_t j = i, nup = 0;
        while (j < n && is_alpha(in[j])) nup += is_upper(in[j++]);
        ++words;
        upper += nup;
        const size_t len = j - i;
        if (nup == 0)
            ++w_lower;
        else if (len == 1)
            ++w_single_upper;
        else if (nup == len)
            ++w_all;
        else if (nup == 1 && is_upper(in[i]))
            ++w_cap;
        else
            ++w_mixed;
        i = j;
    }
    auto count_pair = [&](uint8_t a, uint8_t b) {
        uint64_t c = 0;
        for (size_t i = 0; i + 1 < n; ++i) c += in[i] == a && in[i + 1] == b;
        return c;
    };
    uint64_t dot_sp_up = 0, dot_sp_low = 0, dot_sp_other = 0;
    for (size_t i = 0; i + 2 < n; ++i)
        if (in[i] == '.' && in[i + 1] == ' ') {
            if (is_upper(in[i + 2]))
                ++dot_sp_up;
            else if (is_lower(in[i + 2]))
                ++dot_sp_low;
            else
                ++dot_sp_other;
        }
    int unused = 0;
    for (int b = 0; b < 256; ++b) unused += f0[size_t(b)] == 0;
    std::printf("{\"input\":\"%s\",\"bytes\":%zu,\"distinct_bytes\":%d,\"unused_byte_values\":%d,", json_escape(path).c_str(), n,
                256 - unused, unused);
    std::printf("\"H0_bits_per_byte\":%.4f,\"H1_bits_per_byte\":%.4f,\"H2_bits_per_byte\":%.4f,", n ? entropy_of(f0) / double(n) : 0.0,
                n > 1 ? h1 / double(n - 1) : 0.0, n > 2 ? h2 / double(n - 2) : 0.0);
    std::printf("\"H0_bound_bytes\":%.0f,", entropy_of(f0) / 8);
    std::printf("\"uppercase_letters\":%llu,\"words\":%llu,\"words_lower\":%llu,\"words_capitalized\":%llu,"
                "\"words_single_upper\":%llu,\"words_allcaps\":%llu,\"words_mixed\":%llu,",
                (unsigned long long)upper, (unsigned long long)words, (unsigned long long)w_lower, (unsigned long long)w_cap,
                (unsigned long long)w_single_upper, (unsigned long long)w_all, (unsigned long long)w_mixed);
    std::printf("\"comma\":%llu,\"comma_space\":%llu,\"period\":%llu,\"period_space\":%llu,\"period_space_upper\":%llu,"
                "\"period_space_lower\":%llu,\"period_space_other\":%llu,\"semicolon_space\":%llu,\"colon_space\":%llu,"
                "\"question_space\":%llu,\"exclaim_space\":%llu,\"newline\":%llu,\"newline_space\":%llu}\n",
                (unsigned long long)f0[','], (unsigned long long)count_pair(',', ' '), (unsigned long long)f0['.'],
                (unsigned long long)count_pair('.', ' '), (unsigned long long)dot_sp_up, (unsigned long long)dot_sp_low,
                (unsigned long long)dot_sp_other, (unsigned long long)count_pair(';', ' '), (unsigned long long)count_pair(':', ' '),
                (unsigned long long)count_pair('?', ' '), (unsigned long long)count_pair('!', ' '), (unsigned long long)f0['\n'],
                (unsigned long long)count_pair('\n', ' '));
    return 0;
}

void usage() {
    std::fprintf(stderr,
                 "%s\nusage:\n  hlab encode <spec> <in> <out>\n  hlab decode <in> <out>\n  hlab compress <codec> <in> <out>\n"
                 "  hlab decompress <in> <out>\n"
                 "  hlab pack <spec> <codec> <in> <archive>   (transforms + codec in one archive)\n"
                 "  hlab unpack <archive> <out>              (no options needed)\n"
                 "  hlab bench <spec|none> <codec|none> <in>\n  hlab stats <in>\n"
                 "  hlab costmap <bits> <flags> <in> <out.f32>\n  hlab version\n"
                 "transform stages: case:{char,dbl,word,span,pred[:k]}  punct:{pair,exc,side}:<chars>\n"
                 "                  sent:{fold,x}:<terminators>  dict:{freq,alpha,rev}:<N>  space:nl:<m>\n"
                 "codecs: store huff0 ac0 ac1 ac2 cm[:bits[:flags]]\n"
                 "  (flags, added: 1 fold, 2 sparse, 4 text, 8 mix2, 16 hist, 32 caps)\n"
                 "LTCB setting: hlab pack \"case:word+space:nl:8+dict:alpha:12000\" cm:26:31 enwik9 enwik9.hl\n",
                 kVersion);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        usage();
        return 1;
    }
    const std::string cmd = argv[1];
    try {
        if (cmd == "version") {
            std::printf("%s\n", kVersion);
            return 0;
        }
        if (cmd == "encode" && argc == 5) {
            write_file(argv[4], pipeline_encode(argv[2], read_file(argv[3])));
            return 0;
        }
        if (cmd == "decode" && argc == 4) {
            write_file(argv[3], pipeline_decode(read_file(argv[2])));
            return 0;
        }
        if (cmd == "compress" && argc == 5) {
            write_file(argv[4], codec_compress(argv[2], read_file(argv[3])));
            return 0;
        }
        if (cmd == "decompress" && argc == 4) {
            write_file(argv[3], codec_decompress(read_file(argv[2])));
            return 0;
        }
        // One-step archive: transform pipeline + codec. Everything needed to decode is in the
        // archive, so `unpack` takes no options (Large Text Compression Benchmark rule).
        if (cmd == "pack" && argc == 6) {
            write_file(argv[5], codec_compress(argv[3], pipeline_encode(argv[2], read_file(argv[4]))));
            return 0;
        }
        if (cmd == "unpack" && argc == 4) {
            write_file(argv[3], pipeline_decode(codec_decompress(read_file(argv[2]))));
            return 0;
        }
        if (cmd == "bench" && argc == 5) return cmd_bench(argv[2], argv[3], argv[4]);
        if (cmd == "stats" && argc == 3) return cmd_stats(argv[2]);
        if (cmd == "costmap" && argc == 6) {
            const Bytes in = read_file(argv[4]);
            const auto cost = cm_costmap(in, std::stoi(argv[2]), std::stoi(argv[3]));
            Bytes out(cost.size() * sizeof(float));
            if (!cost.empty()) std::memcpy(out.data(), cost.data(), out.size());
            write_file(argv[5], out);
            double total = 0;
            for (float c : cost) total += c;
            std::printf("{\"bytes\":%zu,\"model_bits\":%.0f,\"model_bytes\":%.0f}\n", in.size(), total, total / 8);
            return 0;
        }
    } catch (const FormatError& e) {
        std::fprintf(stderr, "format error: %s\n", e.what());
        return 2;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    usage();
    return 1;
}
