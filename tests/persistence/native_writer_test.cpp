// SPEC-010-R-06, R-07, R-08, R-09, R-10, R-12, R-14, R-58
#include "jubelle/persistence/native_archive.h"

#include <cstdlib>
#include <iostream>
#include <utility>

using namespace jubelle::persistence;
namespace {
void check(bool ok, int line) {
    if (!ok) {
        std::cerr << "Writer test failed at line " << line << '\n';
        std::exit(EXIT_FAILURE);
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), __LINE__)

struct Fixture {
    NativeManifest manifest;
    std::vector<NativePartView> parts;

    Fixture() {
        manifest.document_id = "00112233-4455-6677-8899-aabbccddeeff";
        manifest.writer = {"1.0.0", {1, 0}, "2026-12-23T12:34:56Z"};
    }

    void add(std::string_view name, std::string_view kind, std::string_view text,
             std::string_view encoding = "json") {
        auto bytes = std::as_bytes(std::span(text));
        auto record = make_part_record(std::string(name), std::string(kind),
                                       std::string(encoding), kind == "score", bytes);
        CHECK(record);
        manifest.parts.push_back(std::move(*record));
        parts.push_back({name, bytes});
        manifest.content_digest = compute_content_digest(manifest.parts).value();
    }

    auto write(std::size_t limit = 1000000) const {
        return write_native_archive(manifest, parts, limit);
    }
};
} // namespace

int main() {
    for (std::size_t n : {0U, 1U, 65535U, 65536U, 131070U}) {
        const std::string payload(n, 'x');
        Fixture f;
        f.add("score/score.json", "score", payload);
        f.add("score/flows/9/flow.json", "flow", "{}");
        f.add("score/flows/9/staves/4.json", "staff", "{}");
        f.add("score/flows/2/flow.json", "flow", "{}");
        f.add("score/layouts/3.json", "layout", "{}");
        f.add(thumbnail_name, "thumbnail", std::string_view("a\0b", 3), "png");
        auto result = f.write();
        CHECK(result);
        CHECK(f.write(result->size()).value() == *result);
        CHECK(!f.write(result->size() - 1));
        CHECK(result->substr(38, native_mime_type.size()) == native_mime_type);
        const auto reader = NativeZipReader::open(*result);
        CHECK(reader);
        const auto& index = reader->index();
        CHECK(index.manifest_index == 7);
        CHECK(index.entries.back().local.method == 8);
        CHECK(reader->stored(0).value() == native_mime_type);
        CHECK(reader->stored(6).value() == std::string_view("a\0b", 3));
        for (std::size_t i = 1; i <= 5; ++i) {
            const auto& h = index.entries[i].local;
            CHECK(h.method == 8 && h.flags == 2048 && h.name == f.parts[i - 1].name);
        }
        CHECK(reader->inflated(1, n).value() == payload);
        auto verified = verify_native_archive(*result);
        CHECK(verified && verified->damage.empty());
        CHECK(verified->manifest.content_digest == f.manifest.content_digest);
        CHECK(verified->manifest.parts.size() == f.parts.size());
    }

    Fixture f;
    f.add("score/score.json", "score", "{}");
    CHECK(!f.write(0));
    CHECK(!write_native_archive(f.manifest, {}, 10000));
    f.manifest.content_digest[0] ^= std::byte{1};
    CHECK(!f.write());
    f.manifest.content_digest[0] ^= std::byte{1};
    f.parts.front().bytes = std::as_bytes(std::span("[]", 2));
    CHECK(!f.write());
    f.parts.front().bytes = std::as_bytes(std::span("{}", 2));
    CHECK(f.write());
    f.add("score/flows/2/staves/4.json", "staff", "{}");
    CHECK(!f.write());
    Fixture extra;
    extra.add("score/score.json", "score", "{}");
    extra.add("ext/example/opaque", "extension", "x", "binary");
    CHECK(!extra.write());
    std::vector<NativePartView> many(65534);
    auto large = write_native_archive(extra.manifest, many, 1000000);
    CHECK(!large && std::get<ArchiveError>(large.error()) == ArchiveError::limit_exceeded);
}
