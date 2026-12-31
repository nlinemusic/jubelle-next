// Synthetic typed values only: no pre-existing score corpus or fixture.
// SPEC-010-R-12/R-14 and writer-side subsets of R-08/R-18/R-58.
#include "jubelle/persistence/native_manifest.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <utility>

using namespace jubelle::persistence;

namespace {

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "Native manifest test failed at line " << line << ": " << expression << '\n';
        std::exit(EXIT_FAILURE);
    }
}
#define CHECK(expression) require(static_cast<bool>(expression), #expression, __LINE__)

std::span<const std::byte> bytes(std::string_view text) {
    return std::as_bytes(std::span(text.data(), text.size()));
}

template <class T>
T take(ManifestResult<T> result) {
    CHECK(result);
    return std::move(result).value();
}

template <class T>
bool failed_with(const ManifestResult<T>& result, ManifestError error) {
    return !result && result.error() == error;
}

constexpr std::array blob_bytes{std::byte{0}, std::byte{255}};
constexpr std::string_view blob_hex =
    "06eb7d6a69ee19e5fbdf749018d3d2abfa04bcbd1365db312eb86dc7169389b8";

NativeManifest example() {
    NativeManifest m;
    m.document_id = "00112233-4455-6677-8899-aabbccddeeff";
    m.writer = {"1.0.0", {1, 0}, "2026-12-23T12:34:56Z"};
    m.parts.push_back(take(make_part_record("score/score.json", "score", "json", true, bytes("{}\n"))));
    m.parts.push_back(take(make_part_record("blobs/" + std::string(blob_hex) + ".bin",
                                           "blob", "binary", false, blob_bytes)));
    m.content_digest = take(compute_content_digest(m.parts));
    return m;
}

void hash_vectors() {
    CHECK(sha256_hex(sha256(bytes(""))) ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex(sha256(bytes("abc"))) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256_hex(sha256(bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))) ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(sha256_hex(sha256(bytes(std::string(1000000, 'a')))) ==
          "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(sha256_hex(sha256(blob_bytes)) == blob_hex);

    // Independent Python hashlib oracle over byte sequence [0, n), exercising
    // both padding branches and direct/full/partial block processing.
    constexpr std::array<std::pair<std::size_t, std::string_view>, 8> boundary_vectors{{
        {55, "463eb28e72f82e0a96c0a4cc53690c571281131f672aa229e0d45ae59b598b59"},
        {56, "da2ae4d6b36748f2a318f23e7ab1dfdf45acdc9d049bd80e59de82a60895f562"},
        {63, "29af2686fd53374a36b0846694cc342177e428d1647515f078784d69cdb9e488"},
        {64, "fdeab9acf3710362bd2658cdc9a29e8f9c757fcf9811603a8c447cd1d9151108"},
        {65, "4bfd2c8b6f1eec7a2afeb48b934ee4b2694182027e6d0fc075074f2fabb31781"},
        {127, "92ca0fa6651ee2f97b884b7246a562fa71250fedefe5ebf270d31c546bfea976"},
        {128, "471fb943aa23c511f6f72f8d1652d9c880cfa392ad80503120547703e56a2be5"},
        {129, "5099c6a56203f9687f7d33f4bfdf576d31dc91f6b695ecea38b2770c87631135"},
    }};
    std::array<std::byte, 129> data{};
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::byte>(i);
    }
    for (const auto& [n, digest] : boundary_vectors) {
        CHECK(sha256_hex(sha256(std::span(data).first(n))) == digest);
    }
}

void digest_rules() {
    auto m = example();
    // SHA-256 of literal ASCII "<name>\t<digest>\n" sorted lines, independently
    // computed with Python hashlib; unlike the writer it hashes a single buffer.
    CHECK(sha256_hex(m.content_digest) ==
          "f676f76bb0b9e8d275414bf70b2c1ace37811135c8a1fc0b6d877dd51e781937");
    std::reverse(m.parts.begin(), m.parts.end());
    CHECK(take(compute_content_digest(m.parts)) == m.content_digest);
    m.parts.push_back(take(make_part_record("META/thumbnail.png", "thumbnail", "png", false, bytes("t1"))));
    CHECK(take(compute_content_digest(m.parts)) == m.content_digest);
    m.parts.back() = take(make_part_record("META/thumbnail.png", "thumbnail", "png", false, bytes("t2")));
    m.writer.saved_at = "2027-01-01T00:00:00Z";
    CHECK(validate_manifest(m));
    CHECK(take(compute_content_digest(m.parts)) == m.content_digest);
    m.parts[0].name += "x";
    CHECK(take(compute_content_digest(m.parts)) != m.content_digest);
    CHECK(failed_with(validate_manifest(m), ManifestError::content_digest_mismatch));

    m = example();
    m.parts[0].digest[0] ^= std::byte{1};
    CHECK(take(compute_content_digest(m.parts)) != m.content_digest);
    CHECK(failed_with(validate_manifest(m), ManifestError::content_digest_mismatch));
    m = example();
    m.parts.push_back(take(make_part_record("ext/future/opaque", "futureKind", "binary", false, bytes("v"))));
    CHECK(take(compute_content_digest(m.parts)) != m.content_digest);
}

void canonical_bytes() {
    auto m = example();
    // Independent sorted JSON construction from the two synthetic records.
    constexpr std::string_view expected =
        R"({"contentDigest":"sha256:f676f76bb0b9e8d275414bf70b2c1ace37811135c8a1fc0b6d877dd51e781937","documentId":"00112233-4455-6677-8899-aabbccddeeff","features":{"compatible":[],"incompatible":[],"readOnly":[],"unverified":[]},"format":"jubelle-score","formatVersion":[1,0],"parts":[{"encoding":"binary","kind":"blob","name":"blobs/06eb7d6a69ee19e5fbdf749018d3d2abfa04bcbd1365db312eb86dc7169389b8.bin","required":false,"sha256":"06eb7d6a69ee19e5fbdf749018d3d2abfa04bcbd1365db312eb86dc7169389b8","size":2},{"encoding":"json","kind":"score","name":"score/score.json","required":true,"sha256":"ca3d163bab055381827226140568f3bef7eaac187cebd76878e0b63e9e442356","size":3}],"role":"score","writer":{"app":"Jubelle","appVersion":"1.0.0","formatVersion":[1,0],"savedAt":"2026-12-23T12:34:56Z"}})" "\n";
    CHECK(take(serialize_manifest(m)) == expected);
    std::reverse(m.parts.begin(), m.parts.end());
    CHECK(take(serialize_manifest(m)) == expected);

    // R-18: control characters are escaped, non-ASCII scalar UTF-8 is literal.
    // Construct a feature name as raw bytes, including embedded NUL.
    std::string special{"quote\"slash\\\b\f\n\r\t"};
    special.push_back('\0');
    special.push_back('\x1f');
    special += "\xC3\xA9\xF0\x9F\x8E\xB5";
    m.features.compatible = {{"z", {1, 2}}, {special, {1, 1}}};
    m.features.unverified = {{special, {1, 1}}};
    auto encoded = take(serialize_manifest(m));
    const std::string escaped = R"(quote\"slash\\\b\f\n\r\t\u0000\u001F)" "\xC3\xA9\xF0\x9F\x8E\xB5";
    CHECK(encoded.find(escaped) != std::string::npos);
    CHECK(encoded.find('\0') == std::string::npos);
    CHECK(encoded.find('\n') == encoded.size() - 1);
    std::reverse(m.features.compatible.begin(), m.features.compatible.end());
    CHECK(take(serialize_manifest(m)) == encoded);
    m.writer.saved_at = "2027-01-01T00:00:00.125Z";
    CHECK(take(serialize_manifest(m)) != encoded);
    CHECK(take(compute_content_digest(m.parts)) == m.content_digest);
}

void metadata_validation() {
    auto m = example();
    CHECK(validate_manifest(m));
    for (auto name : {"/absolute", "ext/../escape", "ext/./name", "ext//bad", "ext/trailing/",
                      "C:/drive", "ext\\bad", "ext/bad\tname", "ext/bad\nname",
                      "ext/\xC3\xA9", "mimetype", "MIMETYPE", "meta/manifest.json"}) {
        CHECK(!is_native_part_name(name));
    }
    CHECK(is_native_part_name("ext/namespace/example.json"));

    auto duplicate = m.parts[0];
    duplicate.name = "Score/Score.json";
    m.parts.push_back(duplicate);
    CHECK(failed_with(compute_content_digest(m.parts), ManifestError::duplicate_part_name));

    m = example();
    m.parts[0].size = max_part_bytes + 1;
    CHECK(failed_with(compute_content_digest(m.parts), ManifestError::part_limit_exceeded));

    std::vector<PartRecord> many(max_listed_parts + 1);
    CHECK(failed_with(compute_content_digest(many), ManifestError::part_limit_exceeded));
    many.clear();
    for (int i = 0; i < 5; ++i) {
        many.push_back({"ext/test/" + std::to_string(i), "extension", "binary", false, max_part_bytes, {}});
    }
    CHECK(failed_with(compute_content_digest(many), ManifestError::part_limit_exceeded));
    many.pop_back();
    CHECK(compute_content_digest(many)); // limit equality allowed

    m = example();
    m.parts[0].required = false;
    CHECK(failed_with(validate_manifest(m), ManifestError::missing_required_part));
    m = example();
    m.parts.push_back({"META/thumbnail.png", "extension", "png", false, 0, {}});
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_part_metadata));
    m = example();
    m.parts.push_back({"meta/THUMBNAIL.png", "extension", "png", false, 0, {}});
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_part_metadata));
    m = example();
    m.document_id[0] = 'A';
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_document_id));
    m = example();
    m.role = static_cast<NativeRole>(99);
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_role));
    m = example();
    m.format_version.major = 0;
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_version));
    m = example();
    for (auto stamp : {"2026-02-29T00:00:00Z", "2026-13-01T00:00:00Z", "2026-01-01T24:00:00Z",
                       "2026-01-01T00:00:00.Z", "2026-01-01T00:00:00+00:00", "truncated"}) {
        m.writer.saved_at = stamp;
        CHECK(failed_with(validate_manifest(m), ManifestError::invalid_writer_stamp));
    }
    m.writer.saved_at = "2028-02-29T23:59:59.001Z";
    CHECK(validate_manifest(m));

    for (auto invalid : {"\xC0\x80", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE2\x82",
                         "\x80", "\xE2\x28\xA1", "\xE0\x80\x80"}) {
        m.writer.app_version = invalid;
        CHECK(failed_with(serialize_manifest(m), ManifestError::invalid_writer_stamp));
    }
    m = example();
    m.features.compatible = {{"same", {1, 1}}};
    m.features.read_only = {{"same", {1, 1}}};
    CHECK(failed_with(validate_manifest(m), ManifestError::invalid_feature));
    m = example();
    m.role = NativeRole::template_score;
    CHECK(take(serialize_manifest(m)).find("\"role\":\"template\"") != std::string::npos);
    m.role = NativeRole::checkpoint;
    CHECK(take(serialize_manifest(m)).find("\"role\":\"checkpoint\"") != std::string::npos);
    m.role = NativeRole::fragment;
    CHECK(failed_with(validate_manifest(m), ManifestError::missing_required_part));
    m.parts = {take(make_part_record("fragment/fragment.json", "fragment", "json", true, bytes("{}"))),
               take(make_part_record("fragment/provenance.json", "provenance", "json", true, bytes("{}")))};
    m.content_digest = take(compute_content_digest(m.parts));
    CHECK(take(serialize_manifest(m)).find("\"role\":\"fragment\"") != std::string::npos);
}

void damage_detection() {
    auto m = example();
    CHECK(verify_part_bytes(m.parts[0], bytes("{}\n")));
    CHECK(verify_part_bytes(m.parts[1], blob_bytes));
    CHECK(failed_with(verify_part_bytes(m.parts[0], bytes("{}")), ManifestError::size_mismatch));
    CHECK(failed_with(verify_part_bytes(m.parts[0], bytes("[]\n")), ManifestError::part_digest_mismatch));

    for (std::size_t i = 0; i < blob_bytes.size(); ++i) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            auto damaged = blob_bytes;
            damaged[i] ^= static_cast<std::byte>(1u << bit);
            CHECK(failed_with(verify_part_bytes(m.parts[1], damaged), ManifestError::part_digest_mismatch));
        }
    }
    m.content_digest[0] ^= std::byte{1};
    CHECK(failed_with(serialize_manifest(m), ManifestError::content_digest_mismatch));
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        return EXIT_FAILURE;
    }
    const std::string_view name = argv[1];
    if (name == "sha256") {
        hash_vectors();
    } else if (name == "digest") {
        digest_rules();
    } else if (name == "canonical") {
        canonical_bytes();
    } else if (name == "metadata") {
        metadata_validation();
    } else if (name == "damage") {
        damage_detection();
    } else {
        return EXIT_FAILURE;
    }
    std::cout << name << ": OK\n";
    return EXIT_SUCCESS;
}
