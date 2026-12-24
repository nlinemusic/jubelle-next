// Isolated synthetic manifest reader tests, SPEC-010-R-08/R-12/R-14/R-18,
// R-22/R-31/R-32/R-36/R-37/R-38/R-58. No real score fixture or archive IO.
#include "jubelle/persistence/native_manifest.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <utility>

using namespace jubelle::persistence;

namespace {

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "Native manifest reader test failed at line " << line << ": "
                  << expression << '\n';
        std::exit(EXIT_FAILURE);
    }
}
#define CHECK(expression) require(static_cast<bool>(expression), #expression, __LINE__)

template <class T>
T take(ManifestResult<T> result) {
    CHECK(result);
    return std::move(result).value();
}

template <class T>
bool failed_with(const ManifestResult<T>& result, ManifestError error) {
    return !result && result.error() == error;
}

std::string edit(std::string_view input, std::string_view from, std::string_view to) {
    std::string result(input);
    const auto at = result.find(from);
    CHECK(at != std::string::npos);
    result.replace(at, from.size(), to);
    return result;
}

std::span<const std::byte> bytes(std::string_view s) {
    return std::as_bytes(std::span(s.data(), s.size()));
}

NativeManifest example() {
    NativeManifest m;
    m.document_id = "abcdef12-3456-789a-bcde-f0123456789a";
    m.writer = {"1.2.3", {1, 0}, "2028-02-29T01:02:03.125Z"};
    m.parts = {
        take(make_part_record("ext/example/new.bin", "future-kind", "future-encoding", false, bytes("x"))),
        take(make_part_record("score/score.json", "score", "json", true, bytes("{}\n"))),
    };
    m.content_digest = take(compute_content_digest(m.parts));
    return m;
}

std::string fixture() {
    return take(serialize_manifest(example()));
}

void roundtrip() {
    // SPEC-010-R-12/R-14/R-18/R-22/R-31/R-38: all role/metadata fields.
    auto m = example();
    m.features.compatible = {{"newFeature", {1, 1}}, {"unicode\xC3\xA9", {1, 2}}};
    m.features.read_only = {{"later", {1, 3}}};
    m.features.incompatible = {{"majorChange", {2, 0}}};
    m.features.unverified = {{"newFeature", {1, 1}}};
    m.parts.push_back(take(make_part_record("META/thumbnail.png", "thumbnail", "png", false, bytes("pixels"))));
    for (auto role : {NativeRole::score, NativeRole::template_score, NativeRole::checkpoint}) {
        m.role = role;
        const auto canonical = take(serialize_manifest(m));
        const auto parsed = take(parse_manifest(canonical));
        CHECK(parsed.role == role);
        CHECK(parsed.document_id == m.document_id);
        CHECK(parsed.writer.app_version == m.writer.app_version);
        CHECK(parsed.writer.saved_at == m.writer.saved_at);
        CHECK(parsed.content_digest == m.content_digest);
        CHECK(parsed.parts.size() == 3);
        CHECK(parsed.parts[1].kind == "future-kind");
        CHECK(parsed.parts[1].encoding == "future-encoding");
        CHECK(parsed.features.compatible.size() == 2);
        CHECK(parsed.features.unverified[0].name == "newFeature");
        CHECK(validate_manifest(parsed));
        CHECK(take(serialize_manifest(parsed)) == canonical);
    }
    m.role = NativeRole::fragment;
    m.parts = {
        take(make_part_record("fragment/fragment.json", "fragment", "json", true, bytes("{}"))),
        take(make_part_record("fragment/provenance.json", "provenance", "json", true, bytes("{}"))),
    };
    m.content_digest = take(compute_content_digest(m.parts));
    const auto encoded = take(serialize_manifest(m));
    const auto parsed = take(parse_manifest(encoded));
    CHECK(parsed.role == NativeRole::fragment);
    CHECK(validate_manifest(parsed));
    CHECK(take(serialize_manifest(parsed)) == encoded);
}

void json_variants() {
    // SPEC-010-R-18: canonical output irrespective of input member order,
    // JSON whitespace, valid escapes, both integer representations.
    auto m = example();
    std::string special = "a\"\\/\b\f\n\r\t";
    special.push_back('\0');
    special += "\xC3\xA9\xF0\x90\x80\x80\xF4\x8F\xBF\xBF";
    m.features.compatible = {{special, {1, 2}}};
    const auto canonical = take(serialize_manifest(m));
    auto json = edit(canonical, R"("format":"jubelle-score","formatVersion":[1,0])",
                     R"("formatVersion" : ["1", "0"], "f\u006frmat" : "jubelle-score")");
    json = edit(json, R"("appVersion":"1.2.3")", R"("appVersion":"1.2.\u0033")");
    json = edit(json, R"("size":3)", R"("size":"3")");
    json = edit(json, R"("score/score.json")", R"("score\/score.json")");
    json = edit(json, special.substr(0, 1) + R"(\"\\/\b\f\n\r\t\u0000)" +
                     "\xC3\xA9\xF0\x90\x80\x80\xF4\x8F\xBF\xBF",
                R"(a\"\\\/\u0008\u000c\u000a\u000d\u0009\u0000\u00e9\ud800\udc00\uDBFF\uDFFF)");
    json = " \r\n\t" + json + "\t ";
    const auto parsed = take(parse_manifest(json));
    CHECK(parsed.features.compatible[0].name == special);
    CHECK(take(serialize_manifest(parsed)) == canonical);
    CHECK(validate_manifest(parsed));

    // R-18: valid raw UTF-8 and escape pairs decode to the same scalar bytes;
    // every digest digit accepts hex case and the writer emits canonical hex.
    auto upper = canonical;
    auto hex = upper.find("sha256:");
    CHECK(hex != std::string::npos);
    hex += 7;
    for (std::size_t i = hex; i < hex + 64; ++i) {
        if (upper[i] >= 'a' && upper[i] <= 'f') {
            upper[i] = static_cast<char>(upper[i] - 'a' + 'A');
        }
    }
    CHECK(take(serialize_manifest(take(parse_manifest(upper)))) == canonical);
}

void bad_json() {
    // SPEC-010-R-18: malformed JSON, unpaired surrogates and invalid UTF-8.
    const auto valid = fixture();
    for (const auto bad : {
            R"("\uD800")", R"("\uDC00")", R"("\uD800\u0041")",
            R"("\uD800\uD800")", R"("\uD800\n")", R"("\u123")",
            R"("\uZZZZ")", R"("\x61")", R"("\q")",
            "\"raw\ncontrol\"", "\"\xC0\x80\"", "\"\xED\xA0\x80\"",
            "\"\xF4\x90\x80\x80\"", "\"\xE2\x82\"", "\"\x80\"",
            "\"\xE2\x28\xA1\"", "\"\xE0\x80\x80\"",
            "\"\xF5\x80\x80\x80\""}) {
        const auto input = edit(valid, R"("1.2.3")", bad);
        CHECK(failed_with(parse_manifest(input), ManifestError::invalid_json));
    }
    for (const auto input : {"", "null", "[]", "{", "{\"format\"", "{\"format\":", "{\"format\":\"",
                             "{\"format\":\"jubelle-score\",}", "{,'x':1}", "[[[[[[[["}) {
        CHECK(!parse_manifest(input));
    }
    CHECK(!parse_manifest("\xEF\xBB\xBF" + valid)); // R-18 no BOM
    CHECK(!parse_manifest(valid + "{}"));
    auto nul = valid;
    nul.push_back('\0');
    CHECK(!parse_manifest(nul));
    CHECK(!parse_manifest(edit(valid, R"("required":true)", R"("required":truex)")));
    CHECK(!parse_manifest(edit(valid, R"("required":true)", R"("required":"true")")));
    CHECK(!parse_manifest(edit(valid, R"("size":3})", R"("size":3,})")));
    CHECK(!parse_manifest(edit(valid, R"("compatible":[])", R"("compatible":[{} ,])")));
    CHECK(!parse_manifest(edit(valid, R"("formatVersion":[1,0])", R"("formatVersion":[1,0,1])")));
    CHECK(!parse_manifest(edit(valid, R"("formatVersion":[1,0])", R"("formatVersion":[1])")));
    // Higher nesting is never traversed or tree-allocated.
    CHECK(!parse_manifest(edit(valid, R"("appVersion":"1.2.3")",
                               "\"appVersion\":" + std::string(100000, '[') + "0")));
}

void schema() {
    // SPEC-010-R-12/R-18: strict typed shape, no duplicate decoded names at
    // any object level; R-32/R-38 ambiguity on unknown manifest members.
    auto m = example();
    m.features.compatible = {{"X", {1, 1}}};
    const auto valid = take(serialize_manifest(m));
    for (const auto& [from, to] : std::array<std::pair<std::string_view, std::string_view>, 5>{{
             {R"("format":"jubelle-score")", R"("format":"jubelle-score","f\u006frmat":"jubelle-score")"},
             {R"("appVersion":"1.2.3")", R"("appVersion":"1.2.3","appVersion":"x")"},
             {R"("incompatible":[])", R"("incompatible":[],"incompatible":[])"},
             {R"("name":"X")", R"("name":"X","na\u006de":"Y")"},
             {R"("size":3)", R"("size":3,"size":4)"}
         }}) {
        CHECK(failed_with(parse_manifest(edit(valid, from, to)), ManifestError::duplicate_member));
    }
    for (const auto& [from, to] : std::array<std::pair<std::string_view, std::string_view>, 5>{{
             {R"("role":"score",)", ""},
             {R"("appVersion":"1.2.3",)", ""},
             {R"("incompatible":[],)", ""},
             {R"("name":"X",)", ""},
             {R"("required":true,)", ""}
         }}) {
        CHECK(failed_with(parse_manifest(edit(valid, from, to)), ManifestError::missing_member));
    }
    for (const auto& [from, to] : std::array<std::pair<std::string_view, std::string_view>, 5>{{
             {R"("role":"score")", R"("role":"score","unknown":null)"},
             {R"("app":"Jubelle")", R"("app":"Jubelle","userName":"private")"},
             {R"("incompatible":[])", R"("incompatible":[],"futureClass":[])"},
             {R"("name":"X")", R"("name":"X","description":{})"},
             {R"("size":3)", R"("size":3,"future":0)"}
         }}) {
        CHECK(failed_with(parse_manifest(edit(valid, from, to)), ManifestError::unknown_member));
    }
    CHECK(failed_with(parse_manifest(edit(valid, "jubelle-score", "other")), ManifestError::invalid_format));
    CHECK(failed_with(parse_manifest(edit(valid, R"("app":"Jubelle")", R"("app":"Other")")),
                      ManifestError::invalid_writer_stamp));
    CHECK(failed_with(parse_manifest(edit(valid, R"("role":"score")", R"("role":"other")")),
                      ManifestError::invalid_role));
    CHECK(failed_with(parse_manifest(edit(valid, m.document_id, "not-a-uuid")), ManifestError::invalid_document_id));
    CHECK(failed_with(parse_manifest(edit(valid, "2028-02-29", "2027-02-29")), ManifestError::invalid_writer_stamp));
    CHECK(failed_with(parse_manifest(edit(valid, "sha256:", "sha512:")), ManifestError::invalid_digest));
    auto bad = valid;
    bad[bad.find("sha256:") + 7] = 'g';
    CHECK(failed_with(parse_manifest(bad), ManifestError::invalid_digest));
    bad = valid;
    bad.erase(bad.find("sha256:") + 7, 1);
    CHECK(failed_with(parse_manifest(bad), ManifestError::invalid_digest));
    CHECK(failed_with(parse_manifest(edit(valid, "ext/example/new.bin", "ext/../bad")),
                      ManifestError::invalid_part_name));
    CHECK(failed_with(parse_manifest(edit(valid, "ext/example/new.bin", "Score/Score.json")),
                      ManifestError::duplicate_part_name));
    CHECK(failed_with(parse_manifest(edit(valid, R"("required":true)", R"("required":false)")),
                      ManifestError::missing_required_part));
    CHECK(failed_with(parse_manifest(edit(valid, R"("incompatible":[])", R"("incompatible":[{"name":"X","since":[1,1]}])")),
                      ManifestError::invalid_feature));
}

void limits() {
    // SPEC-010-R-08/R-18: limit at exact equality, first excess, individual
    // and aggregate record caps, bounded decoded strings, integer overflow.
    auto m = example();
    m.features.compatible = {{"a", {1, 1}}};
    m.features.unverified = {{"a", {1, 1}}};
    const auto valid = take(serialize_manifest(m));
    ManifestReadLimits limits;
    limits.input_bytes = valid.size();
    limits.field_bytes = 71; // sha256: prefix + 64 hex digits
    limits.part_records = 2;
    limits.feature_records = 2;
    CHECK(parse_manifest(valid, limits));
    auto smaller = limits;
    --smaller.input_bytes;
    CHECK(failed_with(parse_manifest(valid, smaller), ManifestError::manifest_limit_exceeded));
    smaller = limits;
    --smaller.field_bytes;
    CHECK(failed_with(parse_manifest(valid, smaller), ManifestError::manifest_limit_exceeded));
    smaller = limits;
    --smaller.part_records;
    CHECK(failed_with(parse_manifest(valid, smaller), ManifestError::manifest_limit_exceeded));
    smaller = limits;
    --smaller.feature_records; // total, not per class
    CHECK(failed_with(parse_manifest(valid, smaller), ManifestError::manifest_limit_exceeded));
    CHECK(failed_with(parse_manifest(edit(valid, "1.2.3", std::string(max_manifest_field_bytes + 1, 'x'))),
                      ManifestError::manifest_limit_exceeded));
    auto too_long = m;
    too_long.writer.app_version = std::string(max_manifest_field_bytes + 1, 'a');
    CHECK(failed_with(serialize_manifest(too_long), ManifestError::manifest_limit_exceeded));
    too_long.writer.app_version.pop_back();
    CHECK(parse_manifest(take(serialize_manifest(too_long))));
    too_long = m;
    too_long.features.compatible[0].name = std::string(max_manifest_field_bytes + 1, 'a');
    CHECK(failed_with(serialize_manifest(too_long), ManifestError::manifest_limit_exceeded));
    // Caller may not loosen the hard field ceiling.
    auto generous = ManifestReadLimits{};
    generous.field_bytes = std::numeric_limits<std::size_t>::max();
    CHECK(failed_with(parse_manifest(edit(valid, "1.2.3", std::string(max_manifest_field_bytes + 1, 'x')), generous),
                      ManifestError::manifest_limit_exceeded));
    // Limits are counted on decoded bytes, including the multi-byte scalar
    // produced by a surrogate pair, not on escape spelling.
    auto escaped = edit(valid, "1.2.3", std::string(67, 'x') + R"(\uD800\uDC00)");
    auto field = ManifestReadLimits{};
    field.field_bytes = 71;
    CHECK(parse_manifest(escaped, field));
    escaped = edit(valid, "1.2.3", std::string(68, 'x') + R"(\uD800\uDC00)");
    CHECK(failed_with(parse_manifest(escaped, field), ManifestError::manifest_limit_exceeded));

    for (auto token : {"-1", "+3", "03", "1.0", "1e1", "1E1", "null",
                       "18446744073709551616", "\"18446744073709551616\"",
                       "\"-1\"", "\"\"", "\"2x\"", "\"3.0\"", "\" 3\"",
                       "9999999999999999999999999999999999999"}) {
        CHECK(failed_with(parse_manifest(edit(valid, R"("size":3)", std::string("\"size\":") + token)),
                          ManifestError::invalid_integer));
    }
    CHECK(failed_with(parse_manifest(edit(valid, R"("size":3)", R"("size":1073741825)")),
                      ManifestError::part_limit_exceeded));
    CHECK(failed_with(parse_manifest(edit(valid, R"("size":3)", R"("size":"18446744073709551615")")),
                      ManifestError::part_limit_exceeded));
    CHECK(failed_with(parse_manifest(edit(valid, R"("formatVersion":[1,0])", R"("formatVersion":[1,4294967296])")),
                      ManifestError::invalid_integer));
    auto last = take(parse_manifest(edit(valid, R"("formatVersion":[1,0])", R"("formatVersion":[1,"4294967295"])")));
    CHECK(last.format_version.minor == std::numeric_limits<std::uint32_t>::max());

    auto capacity = example();
    // Test aggregate size at the native limit without allocating part bytes.
    capacity.parts = {
        {"score/score.json", "score", "json", true, max_part_bytes, {}},
        {"ext/one", "extension", "binary", false, max_part_bytes, {}},
        {"ext/two", "extension", "binary", false, max_part_bytes, {}},
        {"ext/three", "extension", "binary", false, max_part_bytes, {}},
    };
    capacity.content_digest = take(compute_content_digest(capacity.parts));
    auto full = take(serialize_manifest(capacity));
    CHECK(parse_manifest(full));
    // Inject a fifth valid listed part: fail before any part content IO.
    const auto extra = R"({"encoding":"binary","kind":"extension","name":"ext/four","required":false,"sha256":")" +
                       std::string(64, '0') + R"(","size":1},)";
    full = edit(full, R"("parts":[)", R"("parts":[)" + extra);
    CHECK(failed_with(parse_manifest(full), ManifestError::part_limit_exceeded));
}

void compatibility() {
    // SPEC-010-R-32/R-36/R-37/58: priority and caller-defined known features,
    // with unknown feature names unchanged for the preservation layer.
    auto m = example();
    auto decision = classify_manifest_compatibility(take(parse_manifest(take(serialize_manifest(m)))));
    CHECK(decision.access == ManifestAccess::read_write && !decision.needs_migration);
    const auto old = classify_manifest_compatibility(m, {1, 2});
    CHECK(old.access == ManifestAccess::read_write && old.needs_migration);
    CHECK(failed_with(parse_manifest(edit(fixture(), R"("formatVersion":[1,0])", R"("formatVersion":[0,9])")),
                      ManifestError::invalid_version));
    m.format_version = {2, 0};
    CHECK(classify_manifest_compatibility(m).access == ManifestAccess::refuse);
    m.format_version = {1, 1};
    CHECK(classify_manifest_compatibility(m).access == ManifestAccess::read_write_with_notice);
    m.format_version = {1, 0};
    m.features.compatible = {{"optional", {1, 1}}};
    CHECK(classify_manifest_compatibility(m).access == ManifestAccess::read_write_with_notice);
    m.features.read_only = {{"readonly", {1, 1}}};
    CHECK(classify_manifest_compatibility(m).access == ManifestAccess::read_only);
    m.features.incompatible = {{"incompatible", {1, 1}}};
    CHECK(classify_manifest_compatibility(m).access == ManifestAccess::refuse);
    constexpr std::array<std::string_view, 1> one{"incompatible"};
    CHECK(classify_manifest_compatibility(m, {1, 0}, one).access == ManifestAccess::read_only);
    constexpr std::array<std::string_view, 2> two{"incompatible", "readonly"};
    CHECK(classify_manifest_compatibility(m, {1, 0}, two).access == ManifestAccess::read_write_with_notice);
    constexpr std::array<std::string_view, 3> all{"incompatible", "readonly", "optional"};
    CHECK(classify_manifest_compatibility(m, {1, 0}, all).access == ManifestAccess::read_write);
    m.features.unverified = {{"optional", {1, 1}}};
    auto parsed = take(parse_manifest(take(serialize_manifest(m))));
    CHECK(parsed.features.unverified[0].name == "optional");
    CHECK(classify_manifest_compatibility(parsed, {1, 0}, all).access == ManifestAccess::read_write);
    m.format_version = {2, 0};
    CHECK(classify_manifest_compatibility(m, {1, 0}, all).access == ManifestAccess::refuse);
}

void damage() {
    // SPEC-010-R-14/R-58: parse only metadata before compatibility check;
    // mismatch verification is separate. Never claim the package is intact.
    const auto encoded = fixture();
    auto bad = encoded;
    auto at = bad.find("sha256:") + 7;
    bad[at] = bad[at] == '0' ? '1' : '0';
    auto parsed = take(parse_manifest(bad));
    CHECK(classify_manifest_compatibility(parsed).access == ManifestAccess::read_write);
    CHECK(failed_with(validate_manifest(parsed), ManifestError::content_digest_mismatch));
    CHECK(failed_with(verify_part_bytes(parsed.parts[1], bytes("[]\n")), ManifestError::part_digest_mismatch));

    // Every proper truncation before the closing brace must fail. One
    // trailing LF is canonical for writers but not required for readers.
    for (std::size_t n = 0; n < encoded.size() - 1; ++n) {
        CHECK(!parse_manifest(std::string_view(encoded).substr(0, n)));
    }
    CHECK(parse_manifest(std::string_view(encoded).substr(0, encoded.size() - 1)));

    // Deterministic byte mutations, each returned value must be safe to
    // re-validate; not all mutations constitute damage (e.g. appVersion).
    for (std::size_t n = 0; n < encoded.size(); ++n) {
        for (unsigned bit : {0u, 3u, 7u}) {
            auto mutated = encoded;
            mutated[n] = static_cast<char>(static_cast<unsigned char>(mutated[n]) ^ (1u << bit));
            auto result = parse_manifest(mutated);
            if (result && validate_manifest(*result)) {
                const auto again = take(serialize_manifest(*result));
                CHECK(validate_manifest(take(parse_manifest(again))));
            }
        }
    }
}

// SPEC-010-R-08, SPEC-010-R-13, SPEC-010-R-14, SPEC-010-R-37, SPEC-010-R-58
void parts() {
    auto m = take(parse_manifest(fixture()));
    std::vector<NativePartView> input{
        {"score/score.json", bytes("{}\n")}, {"foreign", bytes("ignore")},
        {"ext/example/new.bin", bytes("x")}};
    CHECK(take(verify_manifest_parts(m, input)).damage.empty());
    input.push_back({"FOREIGN", {}});
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::duplicate_part_name));
    input.back() = input.front();
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::duplicate_part_name));
    input.back() = {"../bad", {}};
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::invalid_part_name));
    input.pop_back();
    m.features.read_only.push_back({"future", {1, 0}});
    CHECK(take(verify_manifest_parts(m, input)).compatibility.access == ManifestAccess::read_only);
    m.content_digest.front() ^= std::byte{1};
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::content_digest_mismatch));
    m.format_version.major = 2;
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::incompatible_manifest));
    m.format_version.major = 1;
    m.features.incompatible.push_back({"unknown", {1, 0}});
    CHECK(failed_with(verify_manifest_parts(m, input), ManifestError::incompatible_manifest));
}

// SPEC-010-R-58, SPEC-010-R-59: retain every finding for the caller.
void part_damage() {
    auto m = example();
    m.parts.push_back(take(make_part_record(std::string(thumbnail_name), "thumbnail", "png",
                                            false, bytes("a"))));
    std::vector<NativePartView> input{
        {thumbnail_name, bytes("b")}, {"score/score.json", bytes("{}\n")},
        {"ext/example/new.bin", bytes("x")}};
    auto report = take(verify_manifest_parts(m, input));
    CHECK(report.damage.size() == 1);
    CHECK(report.damage[0].manifest_index == 2);
    CHECK(report.damage[0].reason == ManifestError::part_digest_mismatch);
    input[1].name = "SCORE/score.json";
    input[2].bytes = bytes("xx");
    report = take(verify_manifest_parts(m, input));
    CHECK(report.damage.size() == 3);
    CHECK(report.damage[0].manifest_index == 0);
    CHECK(report.damage[0].reason == ManifestError::size_mismatch);
    CHECK(report.damage[1].manifest_index == 1);
    CHECK(report.damage[1].reason == ManifestError::missing_listed_part);
    CHECK(m.parts[report.damage[1].manifest_index].required);
    input[1] = {"score/score.json", bytes("[]\n")};
    input.pop_back();
    report = take(verify_manifest_parts(m, input));
    CHECK(report.damage.size() == 3);
    CHECK(report.damage[0].reason == ManifestError::missing_listed_part);
    CHECK(report.damage[1].reason == ManifestError::part_digest_mismatch);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        return EXIT_FAILURE;
    }
    const std::string_view name = argv[1];
    if (name == "roundtrip") roundtrip();
    else if (name == "json_variants") json_variants();
    else if (name == "bad_json") bad_json();
    else if (name == "schema") schema();
    else if (name == "limits") limits();
    else if (name == "compatibility") compatibility();
    else if (name == "damage") damage();
    else if (name == "parts") parts();
    else if (name == "part_damage") part_damage();
    else return EXIT_FAILURE;
    std::cout << name << ": OK\n";
    return EXIT_SUCCESS;
}
