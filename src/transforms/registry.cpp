// Stage registry and pipeline container. See transform.hpp for the stream format.
// SPDX-License-Identifier: MIT
#include <stdexcept>

#include "transforms/transform.hpp"

namespace hlab {

namespace {
constexpr uint8_t kPipeMagic0 = 'H';
constexpr uint8_t kPipeMagic1 = 'T';
constexpr uint8_t kPipeVersion = 1;
}  // namespace

std::vector<std::string> split_pipeline(const std::string& spec) {
    std::vector<std::string> parts;
    if (spec.empty() || spec == "none") return parts;
    size_t start = 0;
    while (true) {
        const size_t plus = spec.find('+', start);
        // A '+' inside a stage argument would be ambiguous; stage arguments may not contain '+'.
        parts.push_back(spec.substr(start, plus == std::string::npos ? std::string::npos : plus - start));
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    for (const auto& p : parts)
        if (p.empty()) throw std::invalid_argument("empty stage in pipeline spec: " + spec);
    return parts;
}

std::unique_ptr<Transform> make_stage(const std::string& spec) {
    // "name", "name:mode", or "name:mode:arg" (arg may itself contain ':').
    const size_t c1 = spec.find(':');
    const std::string name = spec.substr(0, c1);
    std::string mode, arg;
    if (c1 != std::string::npos) {
        const size_t c2 = spec.find(':', c1 + 1);
        mode = spec.substr(c1 + 1, c2 == std::string::npos ? std::string::npos : c2 - c1 - 1);
        if (c2 != std::string::npos) arg = spec.substr(c2 + 1);
    }
    if (name == "case") return make_case(mode, arg);
    if (name == "punct") return make_punct(mode, arg);
    if (name == "sent") return make_sentence(mode, arg);
    if (name == "dict") return make_dict(mode, arg);
    if (name == "space") return make_space(mode, arg);
    throw std::invalid_argument("unknown transform stage: " + name);
}

Bytes decode_stage(const Bytes& in) {
    Reader r(in);
    const uint8_t id = r.u8();
    switch (StageId(id)) {
        case StageId::Case: return case_decode(r);
        case StageId::Punct: return punct_decode(r);
        case StageId::Sentence: return sentence_decode(r);
        case StageId::Dict: return dict_decode(r);
        case StageId::Space: return space_decode(r);
    }
    throw FormatError("unknown stage id " + std::to_string(id));
}

Bytes pipeline_encode(const std::string& spec, const Bytes& in) {
    const auto stages = split_pipeline(spec);
    if (stages.size() > 255) throw std::invalid_argument("too many stages");
    Bytes cur = in;
    for (const auto& s : stages) cur = make_stage(s)->encode(cur);
    Bytes out;
    out.reserve(cur.size() + 4);
    out.push_back(kPipeMagic0);
    out.push_back(kPipeMagic1);
    out.push_back(kPipeVersion);
    out.push_back(uint8_t(stages.size()));
    out.insert(out.end(), cur.begin(), cur.end());
    return out;
}

Bytes pipeline_decode(const Bytes& in) {
    Reader r(in);
    if (r.u8() != kPipeMagic0 || r.u8() != kPipeMagic1) throw FormatError("not a transform pipeline stream");
    if (r.u8() != kPipeVersion) throw FormatError("unsupported pipeline version");
    const int n = r.u8();
    Bytes cur(r.pos(), r.end());
    for (int i = 0; i < n; ++i) cur = decode_stage(cur);
    return cur;
}

}  // namespace hlab
