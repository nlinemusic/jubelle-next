#include "jubelle/persistence/native_blobs.h"
// SPEC-010-R-06, R-07, R-08, R-09, R-10, R-12, R-14, R-58
#include "jubelle/persistence/native_archive.h"

#include <chrono>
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

// SPEC-010-R-08, R-09, R-10, R-11, R-12. The same snapshot must save
// identically regardless of the order in which its objects are visited.
std::string pack_blobs(bool reverse) {
    NativeBlobs blobs(6, 2);
    std::string state("a\0b", 3);
    const std::string other("a\0c", 3);
    const auto add_other = [&] { return blobs.add(std::as_bytes(std::span(other)), false); };
    if (reverse) CHECK(add_other());
    const auto ref = blobs.add(std::as_bytes(std::span(state)), false);
    CHECK(ref);
    state[2] = 'x'; // The collector must own the original bytes.
    const auto second = add_other();
    CHECK(second && *second != *ref);
    CHECK(!blobs.add(std::as_bytes(std::span(state)), true));

    const std::string original("a\0b", 3);
    const auto bytes = std::as_bytes(std::span(original));
    CHECK(blobs.add(bytes, true).value() == *ref);
    CHECK(blobs.add(bytes, false).value() == *ref);
    CHECK(blobs.parts().size() == 2);
    CHECK(*ref == "sha256:" + sha256_hex(sha256(bytes)));

    Fixture f;
    const std::string score = "[{\"blob\":\"" + *ref + "\"},{\"blob\":\"" + *second +
                              "\"},{\"blob\":\"" + *ref + "\"}]";
    f.add("score/score.json", "score", score);
    for (const auto& [digest, blob] : blobs.parts()) {
        CHECK(blob.record.required == (digest == sha256(bytes)));
        CHECK(blob.record.name == "blobs/" + sha256_hex(digest) + ".bin");
        f.manifest.parts.push_back(blob.record);
        f.parts.push_back({blob.record.name, blob.bytes});
    }
    f.manifest.content_digest = compute_content_digest(f.manifest.parts).value();
    auto archive = f.write();
    CHECK(archive);
    const auto reader = NativeZipReader::open(*archive);
    CHECK(reader && reader->index().entries.size() == 5);
    CHECK(reader->inflated(1, score.size()).value() == score);
    CHECK(reader->index().entries[2].local.name < reader->index().entries[3].local.name);
    for (std::size_t i : {2U, 3U}) {
        const auto& record = f.manifest.parts[i - 1];
        CHECK(reader->stored(i).value() == (record.required ? original : other));
    }
    return std::move(*archive);
}

void blob_limits() {
    const std::string value = "abc";
    const auto bytes = std::as_bytes(std::span(value));
    NativeBlobs limited(2, 2);
    CHECK(limited.add(bytes, true).error() == ManifestError::part_limit_exceeded);
    CHECK(limited.parts().empty());
    CHECK(limited.add(bytes.first(2), false));
    CHECK(limited.add({}, false)); // Empty state still consumes one part.
    CHECK(limited.add({}, true));
    CHECK(limited.parts().size() == 2);
    NativeBlobs single(100, 1);
    CHECK(single.add(bytes, false));
    CHECK(single.add({}, false).error() == ManifestError::part_limit_exceeded);
    CHECK(single.add(bytes, true));
    CHECK(single.parts().size() == 1);
}

// SPEC-010-R-103, R-09, R-10. Synthetic signatures and embedded NULs
// exercise byte preservation, not image decoding.
void image_assets() {
    const std::string png("\x89PNG\r\n\x1a\n\0p", 10);
    const std::string jpeg("\xff\xd8\xff\xe0\0j\xff\xd9", 8);
    const auto p = std::as_bytes(std::span(png));
    const auto j = std::as_bytes(std::span(jpeg));
    NativeImages images(p.size() + j.size(), 3);
    CHECK(!images.add({}, true));
    CHECK(!images.add(p.first(7), false));
    CHECK(!images.add(j.first(2), false));
    CHECK(images.parts().empty());
    CHECK(images.add(j, false));
    CHECK(images.add(p, true).value() == "sha256:" + sha256_hex(sha256(p)));
    CHECK(images.add(j, true).value() == "sha256:" + sha256_hex(sha256(j)));
    CHECK(images.add(p.first(9), false).error() == ManifestError::part_limit_exceeded);
    CHECK(images.parts().size() == 2);

    Fixture f;
    f.add("score/score.json", "score", "{}");
    for (const auto& [digest, asset] : images.parts()) {
        CHECK(asset.record.required);
        CHECK(asset.record.name == "assets/" + sha256_hex(digest) + (digest == sha256(p) ? ".png" : ".jpg"));
        f.manifest.parts.push_back(asset.record);
        f.parts.push_back({asset.record.name, asset.bytes});
    }
    // Identical opaque data and image data belong to distinct namespaces.
    const auto blob = "blobs/" + sha256_hex(sha256(p)) + ".bin";
    f.add(blob, "blob", png, "binary");
    const auto archive = f.write();
    CHECK(archive);
    const auto reader = NativeZipReader::open(*archive);
    CHECK(reader && reader->index().entries.size() == 6);
    for (std::size_t i : {2U, 3U}) {
        CHECK(reader->index().entries[i].local.method == 0);
        CHECK(reader->stored(i).value() == (f.manifest.parts[i-1].digest == sha256(p) ? png : jpeg));
    }
    CHECK(reader->stored(4).value() == png);

    Fixture mismatch;
    mismatch.add("score/score.json", "score", "{}");
    const auto wrong = "assets/" + sha256_hex(sha256(p)) + ".jpg";
    mismatch.add(wrong, "asset", png, "jpeg");
    CHECK(!mismatch.write());

    Fixture aliases;
    aliases.add("score/score.json", "score", "{}");
    const auto base = "assets/" + sha256_hex(sha256(j));
    const auto longer = base + ".jpeg";
    const auto shorter = base + ".jpg";
    aliases.add(longer, "asset", jpeg, "jpeg");
    aliases.add(shorter, "asset", jpeg, "jpeg");
    CHECK(!aliases.write());

    std::string huge = png;
    huge.resize(max_image_bytes + 1);
    NativeImages unlimited(max_content_bytes);
    CHECK(unlimited.add(std::as_bytes(std::span(huge)), true).error() == ManifestError::part_limit_exceeded);
    CHECK(unlimited.parts().empty());
}
} // namespace

// SPEC-010-R-13, R-14, R-58. Unique payloads expose any mix-up between
// physical ZIP order and the independent lexical order of the manifest.
static void bulk_readback(unsigned count) {
    Fixture f;
    f.add("score/score.json","score","{}");
    std::vector<std::string> payloads;
    payloads.reserve(count);
    f.manifest.parts.reserve(count+1);
    for (unsigned i=1; i<count; ++i) {
        payloads.emplace_back("[" + std::to_string(i) + "]");
        const auto bytes=std::as_bytes(std::span(payloads.back()));
        auto part=make_part_record("score/layouts/"+std::to_string(i)+".json","layout","json",false,bytes);
        CHECK(part);
        f.manifest.parts.push_back(std::move(*part));
    }
    for (std::size_t i=1; i<f.manifest.parts.size(); ++i)
        f.parts.push_back({f.manifest.parts[i].name,std::as_bytes(std::span(payloads[i-1]))});
    f.manifest.content_digest=compute_content_digest(f.manifest.parts).value();
    const auto bytes=f.write(16000000);
    CHECK(bytes);
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    auto report=verify_native_archive(*bytes);
    const auto middle=Clock::now();
    auto opened=load_native_payloads(*bytes);
    const auto stop=Clock::now();
    CHECK(report && report->damage.empty() && opened && opened->integrity==PartIntegrity::intact);
    CHECK(opened->parts.size()==count && opened->report.manifest.content_digest==f.manifest.content_digest);
    for (std::size_t i=0; i<count; ++i) {
        const auto& name=opened->report.manifest.parts[i].name;
        CHECK(opened->parts[i]);
        if (name=="score/score.json") CHECK(*opened->parts[i]=="{}");
        else CHECK(*opened->parts[i]=="["+name.substr(14,name.size()-19)+"]");
    }
    using Millis=std::chrono::duration<double,std::milli>;
    std::cout<<count<<" parts, verify "<<Millis(middle-start).count()
             <<" ms, load "<<Millis(stop-middle).count()<<" ms\n";
}

int main() {
    for (auto count : {10u,1000u,10000u}) bulk_readback(count);
    image_assets();
    blob_limits();
    CHECK(pack_blobs(false) == pack_blobs(true));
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
        const auto loaded = load_native_payloads(*result);
        CHECK(loaded && loaded->integrity == PartIntegrity::intact);
        CHECK(loaded->parts.size() == f.parts.size());
        for (std::size_t i = 0; i < loaded->parts.size(); ++i) {
            CHECK(loaded->parts[i].has_value());
            const auto& name = loaded->report.manifest.parts[i].name;
            if (name == "score/score.json") CHECK(*loaded->parts[i] == payload);
            if (name == thumbnail_name) CHECK(*loaded->parts[i] == std::string_view("a\0b", 3));
        }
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
