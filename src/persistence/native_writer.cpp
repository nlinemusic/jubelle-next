// SPEC-010-R-06..10, R-12, R-14, R-58. Classic single-disk native ZIP.
#include "jubelle/persistence/native_archive.h"
#include "zip_crc_internal.h"
#include "image_internal.h"
#include "jubelle/persistence/native_blobs.h"

#include <algorithm>
#include <charconv>
#include <new>
#include <stdexcept>

namespace jubelle::persistence {
namespace {
using Failure = core::Unexpected<NativeVerificationError>;
using View = std::string_view;

bool id(View text) {
    std::uint64_t value = 0;
    if (text.empty() || text.front() == '0') return false;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

// Enforce observable ordering. Only the model layer knows score order.
struct Order {
    enum Phase { root, flows, layouts, binaries, thumbnail } phase = root;
    View flow;
    View previous;

    bool accept(const PartRecord& part) {
        View name = part.name;
        if (phase == root) {
            phase = flows;
            return name == "score/score.json"; // metadata checked by manifest writer
        }
        if (name == thumbnail_name && phase != thumbnail) {
            phase = thumbnail;
            return part.kind == "thumbnail" && part.encoding == "png";
        }
        if (phase <= binaries && (name.starts_with("assets/") || name.starts_with("blobs/"))) {
            if (name <= previous) return false;
            previous = name;
            phase = binaries;
            const auto hash = sha256_hex(part.digest);
            if (part.kind == "blob")
                return name == "blobs/" + hash + ".bin" && part.encoding == "binary";
            return part.kind == "asset" &&
                ((part.encoding == "png" && name == "assets/" + hash + ".png") ||
                 (part.encoding == "jpeg" && (name == "assets/" + hash + ".jpg" ||
                                               name == "assets/" + hash + ".jpeg")));
        }
        if (part.encoding != "json" || !name.ends_with(".json")) return false;
        name.remove_suffix(5);
        constexpr View layout_prefix = "score/layouts/";
        if (phase <= layouts && name.starts_with(layout_prefix)) {
            phase = layouts;
            return part.kind == "layout" && id(name.substr(layout_prefix.size()));
        }
        constexpr View prefix = "score/flows/";
        if (phase != flows || !name.starts_with(prefix)) return false;
        name.remove_prefix(prefix.size());
        const auto slash = name.find('/');
        if (slash == View::npos || !id(name.substr(0, slash))) return false;
        if (name.substr(slash) == "/flow") {
            flow = name.substr(0, slash);
            return part.kind == "flow";
        }
        constexpr View staff = "/staves/";
        return part.kind == "staff" && name.substr(0, slash) == flow &&
            name.substr(slash).starts_with(staff) && id(name.substr(slash + staff.size()));
    }
};

struct Entry {
    View name;
    View bytes;
    bool deflate;
    std::uint32_t crc = 0;
    std::size_t offset = 0;

    std::uint64_t packed() const {
        const auto blocks = bytes.empty() ? 1 : (bytes.size() + 65534) / 65535;
        return bytes.size() + (deflate ? 5 * blocks : 0);
    }
};

void put(std::string& out, std::uint64_t value, unsigned width = 2) {
    for (unsigned n = 0; n < width; ++n) {
        out.push_back(static_cast<char>(value & 255U));
        value >>= 8;
    }
}

void header(std::string& out, const Entry& e, bool central) {
    put(out, central ? 0x02014b50 : 0x04034b50, 4);
    if (central) put(out, 20);
    put(out, 20);
    put(out, 0x800); // UTF-8
    put(out, e.deflate ? 8U : 0U);
    put(out, 0);
    put(out, 0x21);
    put(out, e.crc, 4);
    put(out, e.packed(), 4);
    put(out, e.bytes.size(), 4);
    put(out, e.name.size());
    put(out, 0);
    if (central) {
        out.append(10, '\0'); // comment length, disk and attributes
        put(out, e.offset, 4);
    }
    out.append(e.name);
}

// RFC 1951 byte-aligned stored blocks, including a final empty block
// for empty input. No compressor state or platform-dependent choices.
void blocks(std::string& out, View bytes) {
    do {
        const auto count = std::min<std::size_t>(65535, bytes.size());
        put(out, count == bytes.size() ? 1U : 0U, 1);
        put(out, count);
        put(out, 65535 - count);
        out.append(bytes.substr(0, count));
        bytes.remove_prefix(count);
    } while (!bytes.empty());
}
} // namespace

core::Result<std::string, NativeVerificationError> write_native_archive(
    const NativeManifest& manifest, std::span<const NativePartView> parts,
    std::size_t output_budget) try {
    if (parts.size() > 65533) return Failure(ArchiveError::limit_exceeded);
    if (parts.size() != manifest.parts.size()) return Failure(ManifestError::missing_listed_part);
    if (manifest.role == NativeRole::fragment || manifest.format_version.major != 1 ||
        manifest.format_version.minor != 0)
        return Failure(ManifestError::incompatible_manifest);

    auto json = serialize_manifest(manifest);
    if (!json) return Failure(json.error());
    std::vector<Entry> entries;
    entries.reserve(parts.size() + 2);
    entries.push_back({"mimetype", native_mime_type, false});
    Order order;
    auto asset_budget = max_asset_bytes;
    const Sha256* previous_asset = nullptr;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const auto& record = manifest.parts[i];
        if (record.name != parts[i].name || record.size != parts[i].bytes.size())
            return Failure(ManifestError::invalid_part_metadata);
        if (!order.accept(record)) return Failure(ArchiveError::unsupported_entry);
        const auto bytes = parts[i].bytes;
        if (record.kind == "asset") {
            if (record.size > max_image_bytes || record.size > asset_budget)
                return Failure(ManifestError::part_limit_exceeded);
            if (detail::image_format(bytes) != record.encoding)
                return Failure(ManifestError::invalid_part_metadata);
            // Digest-sorted names put .jpg and .jpeg aliases next to each other.
            if (previous_asset && *previous_asset == record.digest)
                return Failure(ManifestError::duplicate_part_name);
            previous_asset = &record.digest;
            asset_budget -= record.size;
        }
        const View data = bytes.empty() ? View{} :
            View(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        entries.push_back({record.name, data, record.encoding == "json"});
    }
    entries.push_back({manifest_name, *json, true});

    // Count and per-entry limits bound these sums well below uint64_t.
    std::uint64_t total = 22;
    std::uint64_t unpacked = 0;
    for (const auto& entry : entries) {
        if (entry.name.size() > 65535 || entry.bytes.size() > max_part_bytes)
            return Failure(ArchiveError::limit_exceeded);
        total += 76 + 2 * entry.name.size() + entry.packed();
        unpacked += entry.bytes.size();
    }
    if (total > output_budget || total > 0xffffffffU || unpacked > max_content_bytes)
        return Failure(ArchiveError::limit_exceeded);

    std::string out;
    out.reserve(static_cast<std::size_t>(total));
    for (auto& entry : entries) {
        entry.offset = out.size();
        entry.crc = detail::zip_crc(entry.bytes);
        header(out, entry, false);
        if (entry.deflate) blocks(out, entry.bytes);
        else out.append(entry.bytes);
    }
    const auto start = out.size();
    for (const auto& entry : entries) header(out, entry, true);
    const auto length = out.size() - start;
    put(out, 0x06054b50, 4);
    put(out, 0, 4);
    put(out, entries.size());
    put(out, entries.size());
    put(out, length, 4);
    put(out, start, 4);
    put(out, 0);

    auto checked = verify_native_archive(out);
    if (!checked) return Failure(checked.error());
    const auto access = checked->compatibility.access;
    if (access == ManifestAccess::refuse || access == ManifestAccess::read_only)
        return Failure(ManifestError::incompatible_manifest);
    if (!checked->damage.empty()) return Failure(checked->damage.front().reason);
    return out;
} catch (const std::bad_alloc&) {
    return Failure(ArchiveError::out_of_memory);
} catch (const std::length_error&) {
    return Failure(ArchiveError::limit_exceeded);
}
} // namespace jubelle::persistence
