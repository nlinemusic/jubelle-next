#include "jubelle/persistence/native_manifest.h"
#include "manifest_internal.h"
#include "sha256_internal.h"

#include <algorithm>
#include <charconv>
#include <new>
#include <utility>

namespace jubelle::persistence {
namespace {

template <class T>
auto fail(T error) noexcept {
    return core::Unexpected<T>(error);
}

bool present_text(std::string_view text) noexcept {
    return !text.empty() && detail::valid_utf8(text);
}

char lower_ascii(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
bool equal_name_key(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return lower_ascii(x) == lower_ascii(y);
           });
}
bool name_key_less(std::string_view a, std::string_view b) noexcept {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return lower_ascii(x) < lower_ascii(y); });
}

bool canonical_uuid(std::string_view text) noexcept {
    if (text.size() != 36) {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') {
                return false;
            }
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

int digits(std::string_view text) noexcept {
    int number = 0; // callers take at most four decimal digits
    for (char c : text) {
        if (c < '0' || c > '9') {
            return -1;
        }
        number = number * 10 + (c - '0');
    }
    return number;
}

// Canonical UTC writer timestamp, with optional fractional seconds. A
// leap-second value is structurally permitted at 23:59; this does not
// attempt to maintain an authoritative leap-second calendar.
bool utc_stamp(std::string_view s) noexcept {
    if (s.size() < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' ||
        s[13] != ':' || s[16] != ':' || s.back() != 'Z') {
        return false;
    }
    const int year = digits(s.substr(0, 4));
    const int month = digits(s.substr(5, 2));
    const int day = digits(s.substr(8, 2));
    const int hour = digits(s.substr(11, 2));
    const int minute = digits(s.substr(14, 2));
    const int second = digits(s.substr(17, 2));
    if (year < 0 || month < 1 || month > 12 || day < 1 || hour < 0 ||
        hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60 ||
        (second == 60 && (hour != 23 || minute != 59))) {
        return false;
    }
    constexpr std::array<int, 12> month_days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (day > month_days[static_cast<std::size_t>(month - 1)] + (month == 2 && leap ? 1 : 0)) {
        return false;
    }
    if (s.size() == 20) {
        return true;
    }
    if (s[19] != '.' || s.size() < 22) {
        return false;
    }
    const auto fraction = s.substr(20, s.size() - 21);
    return std::all_of(fraction.begin(), fraction.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::string_view role_name(NativeRole role) noexcept {
    switch (role) {
    case NativeRole::score: return "score";
    case NativeRole::template_score: return "template";
    case NativeRole::checkpoint: return "checkpoint";
    case NativeRole::fragment: return "fragment";
    }
    return {};
}

ManifestResult<void> validate_part(const PartRecord& part) noexcept {
    // Keep files written by this version readable with the native defaults.
    if (part.name.size() > max_manifest_field_bytes || part.kind.size() > max_manifest_field_bytes ||
        part.encoding.size() > max_manifest_field_bytes) {
        return fail(ManifestError::manifest_limit_exceeded);
    }
    if (!is_native_part_name(part.name)) {
        return fail(ManifestError::invalid_part_name);
    }
    if (!present_text(part.kind) || !present_text(part.encoding) ||
        (equal_name_key(part.name, thumbnail_name) && part.name != thumbnail_name) ||
        (part.kind == "thumbnail") != (part.name == thumbnail_name) ||
        (part.name == thumbnail_name && (part.required || part.encoding != "png"))) {
        return fail(ManifestError::invalid_part_metadata);
    }
    if (part.size > max_part_bytes) {
        return fail(ManifestError::part_limit_exceeded);
    }
    return {};
}

ManifestResult<std::vector<const PartRecord*>> ordered_parts(std::span<const PartRecord> parts) {
    if (parts.size() > max_listed_parts) {
        return fail(ManifestError::part_limit_exceeded);
    }
    std::vector<const PartRecord*> sorted;
    sorted.reserve(parts.size());
    std::uint64_t total = 0;
    for (const auto& part : parts) {
        auto status = validate_part(part);
        if (!status) {
            return fail(status.error());
        }
        if (part.size > max_content_bytes - total) {
            return fail(ManifestError::part_limit_exceeded);
        }
        total += part.size;
        sorted.push_back(&part);
    }
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) {
        return name_key_less(a->name, b->name);
    });
    for (std::size_t i = 1; i < sorted.size(); ++i) {
        if (equal_name_key(sorted[i - 1]->name, sorted[i]->name)) {
            return fail(ManifestError::duplicate_part_name);
        }
    }
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->name < b->name; });
    return sorted;
}

bool valid_features(const Features& features) {
    // The unverified list may repeat a name from one of the three
    // compatibility classes (R-39), but not within the same list.
    std::vector<std::string_view> classes;
    for (const auto* list : {&features.compatible, &features.incompatible, &features.read_only}) {
        for (const auto& feature : *list) {
            if (!present_text(feature.name) || feature.since.major == 0) {
                return false;
            }
            classes.push_back(feature.name);
        }
    }
    std::sort(classes.begin(), classes.end());
    if (std::adjacent_find(classes.begin(), classes.end()) != classes.end()) {
        return false;
    }
    classes.clear();
    for (const auto& feature : features.unverified) {
        if (!present_text(feature.name) || feature.since.major == 0) {
            return false;
        }
        classes.push_back(feature.name);
    }
    std::sort(classes.begin(), classes.end());
    return std::adjacent_find(classes.begin(), classes.end()) == classes.end();
}

void put_text(std::string& out, std::string_view value) {
    constexpr std::string_view hex = "0123456789ABCDEF";
    out += '"';
    for (const char ch : value) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: {
            const auto c = static_cast<unsigned char>(ch);
            if (c < 0x20) {
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 0x0fu];
            } else {
                out += ch;
            }
        }
        }
    }
    out += '"';
}

void put_number(std::string& out, std::uint64_t number) {
    // All manifest integers are <= 2^53-1 (format components use u32,
    // part sizes are R-08-bounded), so no large-integer string is needed.
    std::array<char, 20> buffer{};
    const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number);
    out.append(buffer.data(), converted.ptr);
}

void put_version(std::string& out, FormatVersion version) {
    out += '[';
    put_number(out, version.major);
    out += ',';
    put_number(out, version.minor);
    out += ']';
}

bool put_features(std::string& out, const std::vector<Feature>& entries) {
    std::vector<const Feature*> sorted;
    sorted.reserve(entries.size());
    for (const auto& entry : entries) {
        sorted.push_back(&entry);
    }
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->name < b->name; });
    out += '[';
    bool first = true;
    for (const auto* feature : sorted) {
        if (!first) {
            out += ',';
        }
        first = false;
        out += "{\"name\":";
        put_text(out, feature->name);
        out += ",\"since\":";
        put_version(out, feature->since);
        if (out.size() > max_part_bytes) return false;
        out += '}';
    }
    out += ']';
    return true;
}

void put_part(std::string& out, const PartRecord& part) {
    out += "{\"encoding\":";
    put_text(out, part.encoding);
    out += ",\"kind\":";
    put_text(out, part.kind);
    out += ",\"name\":";
    put_text(out, part.name);
    out += ",\"required\":";
    out += part.required ? "true" : "false";
    out += ",\"sha256\":";
    put_text(out, sha256_hex(part.digest));
    out += ",\"size\":";
    put_number(out, part.size);
    out += '}';
}

} // namespace
bool detail::valid_backup_identity(std::string_view id) noexcept { return canonical_uuid(id); }
bool detail::valid_writer_stamp(std::string_view stamp) noexcept { return utc_stamp(stamp); }

// RFC 3629: reject overlong forms, lone continuation bytes, surrogate code
// points, code points above U+10FFFF and incomplete sequences.
bool detail::valid_utf8(std::string_view text) noexcept {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) {
            continue;
        }
        unsigned length = 0;
        std::uint32_t value = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            length = 1;
            value = first & 0x1fu;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            length = 2;
            value = first & 0x0fu;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            length = 3;
            value = first & 0x07u;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (length > text.size() - i) {
            return false;
        }
        for (unsigned j = 0; j < length; ++j) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0u) != 0x80u) {
                return false;
            }
            value = (value << 6) | (next & 0x3fu);
        }
        if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) {
            return false;
        }
    }
    return true;
}

bool detail::ascii_name_less(std::string_view a, std::string_view b) noexcept {
    return name_key_less(a, b);
}

bool is_native_part_name(std::string_view name) noexcept {
    if (name.empty() || equal_name_key(name, "mimetype") || equal_name_key(name, manifest_name)) {
        return false;
    }
    for (const char c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7f ||
            c == '\\' || c == ':') {
            return false;
        }
    }
    for (;;) {
        const auto slash = name.find('/');
        const auto segment = name.substr(0, slash);
        if (segment.empty() || segment == "." || segment.find("..") != std::string_view::npos) {
            return false;
        }
        if (slash == std::string_view::npos) {
            return true;
        }
        name.remove_prefix(slash + 1);
    }
}

ManifestResult<PartRecord> make_part_record(std::string name, std::string kind,
                                           std::string encoding, bool required,
                                           std::span<const std::byte> bytes) {
    PartRecord part{std::move(name), std::move(kind), std::move(encoding), required,
                    static_cast<std::uint64_t>(bytes.size()), {}};
    auto status = validate_part(part);
    if (!status) {
        return fail(status.error());
    }
    part.digest = sha256(bytes);
    return part;
}

ManifestResult<void> verify_part_bytes(const PartRecord& part,
                                       std::span<const std::byte> bytes) noexcept {
    auto status = validate_part(part);
    if (!status) {
        return fail(status.error());
    }
    if (part.size != bytes.size()) {
        return fail(ManifestError::size_mismatch);
    }
    if (part.digest != sha256(bytes)) {
        return fail(ManifestError::part_digest_mismatch);
    }
    return {};
}

ManifestResult<Sha256> compute_content_digest(std::span<const PartRecord> parts) try {
    auto sorted = ordered_parts(parts);
    if (!sorted) {
        return fail(sorted.error());
    }
    detail::Sha256State state;
    auto feed = [&state](std::string_view text) {
        state.update(std::as_bytes(std::span(text.data(), text.size())));
    };
    for (const auto* part : *sorted) {
        if (part->kind == "thumbnail") {
            continue;
        }
        feed(part->name);
        feed("\t");
        feed(sha256_hex(part->digest));
        feed("\n");
    }
    return state.finish();
} catch (const std::bad_alloc&) {
    return fail(ManifestError::out_of_memory);
}

namespace {

ManifestResult<void> validate_manifest_fields(const NativeManifest& manifest) {
    // [confirm] R-08/R-12: share the provisional manifest reader ceilings
    // with the writer so a successful serialized output is not rejected
    // by this version's default reader due to those ceilings.
    if (manifest.writer.app_version.size() > max_manifest_field_bytes ||
        manifest.writer.saved_at.size() > max_manifest_field_bytes) {
        return fail(ManifestError::manifest_limit_exceeded);
    }
    std::size_t records = 0;
    for (const auto* list : {&manifest.features.compatible, &manifest.features.incompatible,
                             &manifest.features.read_only, &manifest.features.unverified}) {
        if (list->size() > max_manifest_feature_records - records) {
            return fail(ManifestError::manifest_limit_exceeded);
        }
        records += list->size();
        for (const auto& feature : *list) {
            if (feature.name.size() > max_manifest_field_bytes) {
                return fail(ManifestError::manifest_limit_exceeded);
            }
        }
    }
    if (manifest.parts.size() > max_listed_parts) {
        return fail(ManifestError::part_limit_exceeded);
    }
    if (role_name(manifest.role).empty()) {
        return fail(ManifestError::invalid_role);
    }
    if (manifest.format_version.major == 0 || manifest.writer.format_version.major == 0) {
        return fail(ManifestError::invalid_version);
    }
    if (!canonical_uuid(manifest.document_id)) {
        return fail(ManifestError::invalid_document_id);
    }
    if (!present_text(manifest.writer.app_version) || !utc_stamp(manifest.writer.saved_at)) {
        return fail(ManifestError::invalid_writer_stamp);
    }
    if (!valid_features(manifest.features)) {
        return fail(ManifestError::invalid_feature);
    }
    if (manifest.role != NativeRole::fragment) {
        const auto root = std::find_if(manifest.parts.begin(), manifest.parts.end(),
                                       [](const auto& part) { return part.name == "score/score.json"; });
        if (root == manifest.parts.end() || !root->required || root->kind != "score" ||
            root->encoding != "json") {
            return fail(ManifestError::missing_required_part);
        }
    } else {
        // R-31 covers the manifest's role and these mandatory JSON names,
        // not their editing/model schema (which belongs to later tasks).
        for (auto name : {"fragment/fragment.json", "fragment/provenance.json"}) {
            if (std::none_of(manifest.parts.begin(), manifest.parts.end(), [name](const auto& part) {
                return part.name == name && part.required && part.encoding == "json";
            })) {
                return fail(ManifestError::missing_required_part);
            }
        }
    }
    return {};
}
} // namespace

ManifestResult<void> detail::validate_manifest_metadata(const NativeManifest& manifest) try {
    auto status = validate_manifest_fields(manifest);
    if (!status) {
        return fail(status.error());
    }
    auto sorted = ordered_parts(manifest.parts);
    if (!sorted) {
        return fail(sorted.error());
    }
    return {};
} catch (const std::bad_alloc&) {
    return fail(ManifestError::out_of_memory);
}

ManifestResult<void> validate_manifest(const NativeManifest& manifest) try {
    auto status = validate_manifest_fields(manifest);
    if (!status) {
        return fail(status.error());
    }
    auto digest = compute_content_digest(manifest.parts);
    if (!digest) {
        return fail(digest.error());
    }
    if (*digest != manifest.content_digest) {
        return fail(ManifestError::content_digest_mismatch);
    }
    return {};
} catch (const std::bad_alloc&) {
    return fail(ManifestError::out_of_memory);
}

ManifestResult<PartVerification> verify_manifest_parts(
    const NativeManifest& manifest, std::span<const NativePartView> supplied,
    FormatVersion supported, std::span<const std::string_view> known_features) try {
    const auto compatibility = classify_manifest_compatibility(manifest, supported, known_features);
    if (compatibility.access == ManifestAccess::refuse) {
        return fail(ManifestError::incompatible_manifest);
    }
    if (supplied.size() > max_listed_parts) {
        return fail(ManifestError::part_limit_exceeded);
    }
    std::vector<const NativePartView*> index;
    index.reserve(supplied.size());
    std::uint64_t total = 0;
    for (const auto& entry : supplied) {
        if (entry.name.size() > max_manifest_field_bytes || !is_native_part_name(entry.name)) {
            return fail(ManifestError::invalid_part_name);
        }
        if (entry.bytes.size() > max_part_bytes || entry.bytes.size() > max_content_bytes - total) {
            return fail(ManifestError::part_limit_exceeded);
        }
        total += entry.bytes.size();
        index.push_back(&entry);
    }
    std::sort(index.begin(), index.end(), [](auto a, auto b) {
        return name_key_less(a->name, b->name);
    });
    for (std::size_t i = 1; i < index.size(); ++i) {
        if (equal_name_key(index[i - 1]->name, index[i]->name)) {
            return fail(ManifestError::duplicate_part_name);
        }
    }
    if (auto status = validate_manifest(manifest); !status) {
        return fail(status.error());
    }
    PartVerification report{compatibility, {}};
    for (std::size_t i = 0; i < manifest.parts.size(); ++i) {
        const auto& part = manifest.parts[i];
        const auto found = std::lower_bound(index.begin(), index.end(), part.name,
            [](auto entry, std::string_view name) { return name_key_less(entry->name, name); });
        // A key collision is unsafe, but only an exact name supplies a listed part.
        if (found == index.end() || (*found)->name != part.name) {
            report.damage.push_back({i, ManifestError::missing_listed_part});
        } else if (auto status = verify_part_bytes(part, (*found)->bytes); !status) {
            report.damage.push_back({i, status.error()});
        }
    }
    return report;
} catch (const std::bad_alloc&) {
    return fail(ManifestError::out_of_memory);
}

ManifestResult<std::string> serialize_manifest(const NativeManifest& manifest) try {
    auto status = validate_manifest(manifest);
    if (!status) {
        return fail(status.error());
    }
    // The keys here are fixed by R-12, in Unicode code-point order (ASCII).
    std::string out = "{\"contentDigest\":";
    put_text(out, "sha256:" + sha256_hex(manifest.content_digest));
    out += ",\"documentId\":";
    put_text(out, manifest.document_id);
    out += ",\"features\":{\"compatible\":";
    if (!put_features(out, manifest.features.compatible)) return fail(ManifestError::manifest_limit_exceeded);
    out += ",\"incompatible\":";
    if (!put_features(out, manifest.features.incompatible)) return fail(ManifestError::manifest_limit_exceeded);
    out += ",\"readOnly\":";
    if (!put_features(out, manifest.features.read_only)) return fail(ManifestError::manifest_limit_exceeded);
    out += ",\"unverified\":";
    if (!put_features(out, manifest.features.unverified)) return fail(ManifestError::manifest_limit_exceeded);
    out += "},\"format\":\"jubelle-score\",\"formatVersion\":";
    put_version(out, manifest.format_version);
    out += ",\"parts\":[";
    auto sorted = ordered_parts(manifest.parts);
    if (!sorted) {
        return fail(sorted.error());
    }
    bool first = true;
    for (const auto* part : *sorted) {
        if (!first) {
            out += ',';
        }
        first = false;
        put_part(out, *part);
        if (out.size() > max_part_bytes) return fail(ManifestError::manifest_limit_exceeded);
    }
    out += "],\"role\":";
    put_text(out, role_name(manifest.role));
    out += ",\"writer\":{\"app\":\"Jubelle\",\"appVersion\":";
    put_text(out, manifest.writer.app_version);
    out += ",\"formatVersion\":";
    put_version(out, manifest.writer.format_version);
    out += ",\"savedAt\":";
    put_text(out, manifest.writer.saved_at);
    out += "}}\n";
    if (out.size() > max_part_bytes) {
        return fail(ManifestError::manifest_limit_exceeded);
    }
    return out;
} catch (const std::bad_alloc&) {
    return fail(ManifestError::out_of_memory);
}

} // namespace jubelle::persistence
