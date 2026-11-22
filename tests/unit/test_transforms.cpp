// Unit + regression tests for the text transforms. Expected payloads pin the stream formats:
// a change in any of them must be deliberate (bump the stage version).
// SPDX-License-Identifier: MIT
#include <string>

#include "../testlib.hpp"
#include "transforms/transform.hpp"

using namespace hlab;

namespace {

Bytes B(const std::string& s) { return Bytes(s.begin(), s.end()); }

// Encodes with one stage and returns the payload with the stage header stripped.
// `header` is the expected header length (stage id, version, params, token set).
std::string payload(const std::string& spec, const std::string& text, size_t header) {
    const Bytes enc = make_stage(spec)->encode(B(text));
    CHECK(decode_stage(enc) == B(text));
    return std::string(enc.begin() + ptrdiff_t(header), enc.end());
}

constexpr char T1 = 0x01, T2 = 0x02, T3 = 0x03, T4 = 0x04;

}  // namespace

TEST(case_char_format) {
    // header: id ver mode | flags tok
    CHECK(payload("case:char", "The NASA iPhone", 5) == std::string() + T1 + "the " + T1 + "n" + T1 + "a" + T1 + "s" + T1 + "a i" + T1 + "phone");
}

TEST(case_dbl_format) {
    CHECK(payload("case:dbl", "The NASA iPhone", 5) == std::string() + T1 + "the " + T1 + T1 + "nasa i" + T1 + "phone");
}

TEST(case_word_format) {
    CHECK(payload("case:word", "The NASA iPhone A", 6) ==
          std::string() + T1 + "the " + T2 + "nasa i" + T1 + "phone " + T1 + "a");
}

TEST(case_span_format) {
    // "NASA HQ, USA" is one span; "A" (len 1) alone never opens a span.
    CHECK(payload("case:span", "NASA HQ, USA ok A", 7) == std::string() + T2 + "nasa hq, usa" + T3 + " ok " + T1 + "a");
}

TEST(case_pred_learns_sentence_contexts) {
    // After ". " capitals dominate -> context (".", " ") is learned, so those capitals are free and
    // the lowercase exception gets NOCAP.
    std::string text;
    for (int i = 0; i < 10; ++i) text += "x. The ";
    text += "x. the";
    const Bytes enc = make_stage("case:pred:2")->encode(B(text));
    CHECK(decode_stage(enc) == B(text));
    // header: id ver mode k varint(count=1) ctx(2 bytes) flags 3 tokens  = 4+1+2+1+3 = 11
    CHECK(enc[3] == 2 && enc[4] == 1 && enc[5] == ' ' && enc[6] == '.');
    const std::string body(enc.begin() + 11, enc.end());
    std::string expect;
    for (int i = 0; i < 10; ++i) expect += "x. the ";
    expect += std::string("x. ") + T3 + "the";
    CHECK(body == expect);
}

TEST(punct_pair_format) {
    CHECK(payload("punct:pair:,;", "a, b,c; d;", 9) == std::string("a") + T1 + "b,c" + T2 + "d;");
}

TEST(punct_exc_format) {
    CHECK(payload("punct:exc:,", "a, b,c,", 7) == std::string("a,b") + T1 + ",c" + T1 + ",");
}

TEST(punct_side_format) {
    // header: id ver mode n set | varint(main_len)  main  bitmap
    const Bytes enc = make_stage("punct:side:,")->encode(B("a, b,c, "));
    CHECK(decode_stage(enc) == B("a, b,c, "));
    const std::string body(enc.begin() + 5, enc.end());
    CHECK(body == std::string("\x06") + "a,b,c," + char(0xA0));  // bits 1,0,1 -> 101 00000
}

TEST(sentence_fold_format) {
    // header: id ver mode n '.' flags tok = 7
    CHECK(payload("sent:fold:.", "End. Next. low. 3.14 .  X", 7) == std::string("End") + T1 + "next. low. 3.14 .  X");
}

TEST(sentence_x_format) {
    // tokens: S_. = 1, NOCAP = 2 ; header = 8
    CHECK(payload("sent:x:.", "End. Next. low. 3.14", 8) == std::string("End") + T1 + "next" + T1 + T2 + "low" + T1 + "3.14");
}

TEST(space_nl_format) {
    std::string text;
    for (int i = 0; i < 20; ++i) text += "\n  <a>\n    <b>";
    const Bytes enc = make_stage("space:nl:2")->encode(B(text));
    CHECK(decode_stage(enc) == B(text));
    CHECK(enc.size() < text.size() - 100);
}

TEST(dict_freq_basic) {
    std::string text;
    for (int i = 0; i < 50; ++i) text += "the quick brown fox jumps over the lazy dog. ";
    const Bytes enc = make_stage("dict:freq:16")->encode(B(text));
    CHECK(decode_stage(enc) == B(text));
    CHECK(enc.size() < text.size() * 7 / 10);
    const Bytes enc2 = make_stage("dict:alpha:16")->encode(B(text));
    CHECK(decode_stage(enc2) == B(text));
}

TEST(pipeline_order_and_magic) {
    const std::string text = "Hello, World. The end, NASA.";
    for (const char* spec : {"none", "case:word", "sent:fold:.+case:word+punct:pair:,", "case:pred:1+dict:freq:8+space:nl:4"}) {
        const Bytes enc = pipeline_encode(spec, B(text));
        CHECK(enc[0] == 'H' && enc[1] == 'T');
        CHECK(pipeline_decode(enc) == B(text));
    }
}

TEST(transform_specs_rejected) {
    CHECK_THROWS(make_stage("nosuch"));
    CHECK_THROWS(make_stage("case:bogus"));
    CHECK_THROWS(make_stage("punct:pair: "));
    CHECK_THROWS(make_stage("punct:pair:a"));
    CHECK_THROWS(make_stage("case:pred:9"));
    CHECK_THROWS(split_pipeline("case:word++punct"));
}
