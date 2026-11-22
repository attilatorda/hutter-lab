// Reversible transform framework.
//
// A *stage* is one reversible byte-to-byte transform. A *pipeline* is an ordered list of stages,
// written as a spec string such as  "sent:fold:.+case:word+punct:pair:,"  (applied left to right).
//
// Stream format of a pipeline (all stages are self-describing, so decoding needs no spec):
//
//     'H' 'T' <format-version=1> <n-stages>  <stage_n header+payload ( ... stage_1 ... )>
//
// Each stage output begins with  <stage-id> <stage-version> <stage params...>  followed by its payload.
// The payload of stage k is the encoding of stage k-1's output, so decoding peels stages from the outside.
//
// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/common.hpp"

namespace hlab {

enum class StageId : uint8_t {
    Case = 0x01,
    Punct = 0x02,
    Sentence = 0x03,
    Dict = 0x04,
    Space = 0x05,
};

class Transform {
public:
    virtual ~Transform() = default;
    // Canonical spec of this stage, e.g. "case:word".
    virtual std::string spec() const = 0;
    // Encodes `in`; the result starts with this stage's id, version and parameters.
    virtual Bytes encode(const Bytes& in) const = 0;
};

// Parses one stage spec ("name:mode:arg"); throws std::invalid_argument on unknown specs.
std::unique_ptr<Transform> make_stage(const std::string& spec);

// Decodes a single stage stream (dispatching on its leading stage id). Throws FormatError.
Bytes decode_stage(const Bytes& in);

// Splits a pipeline spec on '+'. "none" or "" yields an empty list.
std::vector<std::string> split_pipeline(const std::string& spec);

Bytes pipeline_encode(const std::string& spec, const Bytes& in);
Bytes pipeline_decode(const Bytes& in);

// Per-stage decoders (reader positioned just after the stage-id byte).
Bytes case_decode(Reader& r);
Bytes punct_decode(Reader& r);
Bytes sentence_decode(Reader& r);
Bytes dict_decode(Reader& r);
Bytes space_decode(Reader& r);

// Per-stage factories (arguments are the parts of the spec after the stage name).
std::unique_ptr<Transform> make_case(const std::string& mode, const std::string& arg);
std::unique_ptr<Transform> make_punct(const std::string& mode, const std::string& arg);
std::unique_ptr<Transform> make_sentence(const std::string& mode, const std::string& arg);
std::unique_ptr<Transform> make_dict(const std::string& mode, const std::string& arg);
std::unique_ptr<Transform> make_space(const std::string& mode, const std::string& arg);

// ASCII helpers used by text transforms. Only ASCII letters are case-transformed; UTF-8 bytes
// (>= 0x80) are treated as non-letters so the transforms are byte-exact on any input.
inline bool is_upper(uint8_t c) { return c >= 'A' && c <= 'Z'; }
inline bool is_lower(uint8_t c) { return c >= 'a' && c <= 'z'; }
inline bool is_alpha(uint8_t c) { return is_upper(c) || is_lower(c); }
inline uint8_t to_lower(uint8_t c) { return is_upper(c) ? uint8_t(c + 32) : c; }
inline uint8_t to_upper(uint8_t c) { return is_lower(c) ? uint8_t(c - 32) : c; }

}  // namespace hlab
