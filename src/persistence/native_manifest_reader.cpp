// Bounded native format-1 manifest reader (SPEC-010-R-08, R-12, R-18).
#include "manifest_internal.h"

#include <algorithm>
#include <initializer_list>
#include <limits>
#include <new>
#include <utility>

namespace jubelle::persistence {
namespace {

// Local control flow only; the public boundary returns a typed error value.
struct ParseFailure {
    ManifestError error;
};

[[noreturn]] void reject(ManifestError error = ManifestError::invalid_json) {
    throw ParseFailure{error};
}

int hex_digit(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

// This is a schema-directed reader, not a generic JSON parser. At most
// five containers are nested on any valid path. No input-driven recursion,
// arbitrary tree allocations, filesystem access or string/C-string confusion.
class Reader {
public:
    Reader(std::string_view input, ManifestReadLimits limits)
        : input_(input), limits_(limits) {
        // No caller may exceed the native package profile.
        limits_.input_bytes = std::min(limits_.input_bytes, static_cast<std::size_t>(max_part_bytes));
        limits_.part_records = std::min(limits_.part_records, max_listed_parts);
        limits_.field_bytes = std::min(limits_.field_bytes, max_manifest_field_bytes);
        limits_.feature_records = std::min(limits_.feature_records, max_manifest_feature_records);
        if (input_.size() > limits_.input_bytes) {
            reject(ManifestError::manifest_limit_exceeded);
        }
    }

    NativeManifest read() {
        NativeManifest manifest;
        object({"contentDigest", "documentId", "features", "format", "formatVersion",
                "parts", "role", "writer"}, [&](std::size_t index) {
            switch (index) {
            case 0: manifest.content_digest = digest(true); break;
            case 1: manifest.document_id = string(); break;
            case 2: manifest.features = features(); break;
            case 3:
                if (string() != "jubelle-score") {
                    reject(ManifestError::invalid_format);
                }
                break;
            case 4: manifest.format_version = version(); break;
            case 5: list(manifest.parts, limits_.part_records, [&] { return part(); }); break;
            case 6: manifest.role = role(); break;
            case 7: manifest.writer = writer(); break;
            }
        });
        whitespace();
        if (position_ != input_.size()) {
            reject();
        }
        return manifest;
    }

private:
    void whitespace() noexcept {
        while (position_ < input_.size()) {
            const char c = input_[position_];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                break;
            }
            ++position_;
        }
    }

    bool consume(char wanted) noexcept {
        whitespace();
        if (position_ < input_.size() && input_[position_] == wanted) {
            ++position_;
            return true;
        }
        return false;
    }

    void expect(char wanted) {
        if (!consume(wanted)) {
            reject();
        }
    }

    char next() {
        if (position_ == input_.size()) {
            reject();
        }
        return input_[position_++];
    }

    // Each decoded string is bounded while it is being built, including
    // multi-byte scalars created by escapes. UTF-8 is then checked once.
    void append(std::string& out, char c) const {
        if (out.size() >= limits_.field_bytes) {
            reject(ManifestError::manifest_limit_exceeded);
        }
        out.push_back(c);
    }

    void scalar(std::string& out, std::uint32_t value) const {
        const auto byte = [&](std::uint32_t b) { append(out, static_cast<char>(b)); };
        if (value < 0x80u) {
            byte(value);
        } else if (value < 0x800u) {
            byte(0xc0u | (value >> 6));
            byte(0x80u | (value & 0x3fu));
        } else if (value < 0x10000u) {
            byte(0xe0u | (value >> 12));
            byte(0x80u | ((value >> 6) & 0x3fu));
            byte(0x80u | (value & 0x3fu));
        } else {
            byte(0xf0u | (value >> 18));
            byte(0x80u | ((value >> 12) & 0x3fu));
            byte(0x80u | ((value >> 6) & 0x3fu));
            byte(0x80u | (value & 0x3fu));
        }
    }

    std::uint32_t code_unit() {
        std::uint32_t n = 0;
        for (int i = 0; i < 4; ++i) {
            const int h = hex_digit(next());
            if (h < 0) {
                reject();
            }
            n = (n << 4) | static_cast<std::uint32_t>(h);
        }
        return n;
    }

    void escaped(std::string& out) {
        switch (next()) {
        case '"': append(out, '"'); break;
        case '\\': append(out, '\\'); break;
        case '/': append(out, '/'); break;
        case 'b': append(out, '\b'); break;
        case 'f': append(out, '\f'); break;
        case 'n': append(out, '\n'); break;
        case 'r': append(out, '\r'); break;
        case 't': append(out, '\t'); break;
        case 'u': {
            std::uint32_t value = code_unit();
            if (value >= 0xd800u && value <= 0xdbffu) {
                // A high surrogate must be immediately followed by a low one.
                if (next() != '\\' || next() != 'u') {
                    reject();
                }
                const auto low = code_unit();
                if (low < 0xdc00u || low > 0xdfffu) {
                    reject();
                }
                value = 0x10000u + ((value - 0xd800u) << 10) + (low - 0xdc00u);
            } else if (value >= 0xdc00u && value <= 0xdfffu) {
                reject();
            }
            scalar(out, value);
            break;
        }
        default: reject();
        }
    }

    std::string string() {
        expect('"');
        std::string out;
        for (;;) {
            const char c = next();
            if (c == '"') {
                break;
            }
            if (c == '\\') {
                escaped(out);
            } else {
                if (static_cast<unsigned char>(c) < 0x20) {
                    reject();
                }
                append(out, c);
            }
        }
        if (!detail::valid_utf8(out)) {
            reject();
        }
        return out;
    }

    // Expected members are all mandatory in R-12. Compare DECODED keys so
    // e.g. "name" and "na\u006de" cannot evade the duplicate check.
    template <class ReadMember>
    void object(std::initializer_list<std::string_view> members, ReadMember read_member) {
        expect('{');
        std::uint32_t seen = 0;
        if (!consume('}')) {
            do {
                const auto key = string();
                const auto found = std::find(members.begin(), members.end(), key);
                if (found == members.end()) {
                    // [confirm] R-32/R-38: no manifest-member extension store.
                    reject(ManifestError::unknown_member);
                }
                const auto index = static_cast<std::size_t>(found - members.begin());
                const auto flag = std::uint32_t{1} << index;
                if ((seen & flag) != 0) {
                    reject(ManifestError::duplicate_member);
                }
                seen |= flag;
                expect(':');
                read_member(index);
            } while (consume(','));
            expect('}');
        }
        if (seen != ((std::uint32_t{1} << members.size()) - 1u)) {
            reject(ManifestError::missing_member);
        }
    }

    template <class T, class ReadItem>
    void list(std::vector<T>& out, std::size_t count_limit, ReadItem read_item) {
        expect('[');
        if (consume(']')) {
            return;
        }
        do {
            if (out.size() >= count_limit) {
                reject(ManifestError::manifest_limit_exceeded);
            }
            out.push_back(read_item());
        } while (consume(','));
        expect(']');
    }

    static std::uint64_t decimal(std::string_view text, std::uint64_t maximum) {
        if (text.empty()) {
            reject(ManifestError::invalid_integer);
        }
        std::uint64_t result = 0;
        for (char c : text) {
            if (!digit(c)) {
                reject(ManifestError::invalid_integer);
            }
            const auto d = static_cast<std::uint64_t>(c - '0');
            if (d > maximum || result > (maximum - d) / 10) {
                reject(ManifestError::invalid_integer);
            }
            result = result * 10 + d;
        }
        return result;
    }

    std::uint64_t integer(std::uint64_t maximum) {
        whitespace();
        if (position_ < input_.size() && input_[position_] == '"') {
            // R-18(4): every integer member accepts decimal strings too.
            return decimal(string(), maximum);
        }
        const std::size_t start = position_;
        // No manifest integer is signed or a real number.
        while (position_ < input_.size() && digit(input_[position_])) {
            if (position_ - start >= 20) {
                reject(ManifestError::invalid_integer); // uint64_t ceiling
            }
            ++position_;
        }
        const auto text = input_.substr(start, position_ - start);
        if (text.size() > 1 && text.front() == '0') {
            reject(ManifestError::invalid_integer); // invalid JSON number token
        }
        if (position_ < input_.size()) {
            const char c = input_[position_];
            if (c == '.' || c == 'e' || c == 'E') {
                reject(ManifestError::invalid_integer);
            }
        }
        return decimal(text, maximum);
    }

    FormatVersion version() {
        expect('[');
        const auto max = std::numeric_limits<std::uint32_t>::max();
        const auto major = static_cast<std::uint32_t>(integer(max));
        expect(',');
        const auto minor = static_cast<std::uint32_t>(integer(max));
        expect(']');
        return {major, minor};
    }

    bool boolean() {
        whitespace();
        auto remaining = input_.substr(position_);
        if (remaining.starts_with("true")) {
            position_ += 4;
            return true;
        }
        if (remaining.starts_with("false")) {
            position_ += 5;
            return false;
        }
        reject();
    }

    Sha256 digest(bool prefixed) {
        const auto value = string();
        std::string_view hex = value;
        if (prefixed) {
            if (!hex.starts_with("sha256:")) {
                reject(ManifestError::invalid_digest);
            }
            hex.remove_prefix(7);
        }
        if (hex.size() != 64) {
            reject(ManifestError::invalid_digest);
        }
        Sha256 result{};
        for (std::size_t i = 0; i < result.size(); ++i) {
            const int high = hex_digit(hex[2 * i]);
            const int low = hex_digit(hex[2 * i + 1]);
            if (high < 0 || low < 0) {
                reject(ManifestError::invalid_digest);
            }
            result[i] = static_cast<std::byte>((high << 4) | low);
        }
        return result;
    }

    NativeRole role() {
        const auto name = string();
        if (name == "score") return NativeRole::score;
        if (name == "template") return NativeRole::template_score;
        if (name == "checkpoint") return NativeRole::checkpoint;
        if (name == "fragment") return NativeRole::fragment;
        reject(ManifestError::invalid_role);
    }

    Feature feature() {
        if (feature_count_ >= limits_.feature_records) {
            reject(ManifestError::manifest_limit_exceeded);
        }
        ++feature_count_;
        Feature result;
        object({"name", "since"}, [&](std::size_t index) {
            if (index == 0) {
                result.name = string();
            } else {
                result.since = version();
            }
        });
        return result;
    }

    Features features() {
        Features result;
        object({"compatible", "incompatible", "readOnly", "unverified"}, [&](std::size_t index) {
            auto* entries = &result.compatible;
            switch (index) {
            case 1: entries = &result.incompatible; break;
            case 2: entries = &result.read_only; break;
            case 3: entries = &result.unverified; break;
            }
            list(*entries, limits_.feature_records, [&] { return feature(); });
        });
        return result;
    }

    WriterStamp writer() {
        WriterStamp result;
        object({"app", "appVersion", "formatVersion", "savedAt"}, [&](std::size_t index) {
            switch (index) {
            case 0:
                if (string() != "Jubelle") {
                    reject(ManifestError::invalid_writer_stamp);
                }
                break;
            case 1: result.app_version = string(); break;
            case 2: result.format_version = version(); break;
            case 3: result.saved_at = string(); break;
            }
        });
        return result;
    }

    PartRecord part() {
        PartRecord result;
        object({"encoding", "kind", "name", "required", "sha256", "size"}, [&](std::size_t index) {
            switch (index) {
            case 0: result.encoding = string(); break;
            case 1: result.kind = string(); break;
            case 2: result.name = string(); break;
            case 3: result.required = boolean(); break;
            case 4: result.digest = digest(false); break;
            case 5: result.size = integer(std::numeric_limits<std::uint64_t>::max()); break;
            }
        });
        return result;
    }

    std::string_view input_;
    ManifestReadLimits limits_;
    std::size_t position_ = 0;
    std::size_t feature_count_ = 0;
};

bool precedes(FormatVersion a, FormatVersion b) noexcept {
    return a.major < b.major || (a.major == b.major && a.minor < b.minor);
}

} // namespace

ManifestResult<NativeManifest> parse_manifest(std::string_view json, ManifestReadLimits limits) try {
    auto manifest = Reader(json, limits).read();
    const auto metadata = detail::validate_manifest_metadata(manifest);
    if (!metadata) {
        return core::Unexpected(metadata.error());
    }
    return manifest;
} catch (const ParseFailure& failure) {
    return core::Unexpected(failure.error);
} catch (const std::bad_alloc&) {
    return core::Unexpected(ManifestError::out_of_memory);
}

ManifestCompatibility classify_manifest_compatibility(
    const NativeManifest& manifest, FormatVersion supported,
    std::span<const std::string_view> known_features) noexcept {
    const auto older = precedes(manifest.format_version, supported);
    const auto unknown = [&](const std::vector<Feature>& entries) {
        return std::any_of(entries.begin(), entries.end(), [&](const Feature& f) {
            return std::find(known_features.begin(), known_features.end(), f.name) ==
                   known_features.end();
        });
    };
    if (manifest.format_version.major == 0 || manifest.format_version.major > supported.major ||
        unknown(manifest.features.incompatible)) {
        return {ManifestAccess::refuse, false};
    }
    if (unknown(manifest.features.read_only)) {
        return {ManifestAccess::read_only, older};
    }
    if (precedes(supported, manifest.format_version) || unknown(manifest.features.compatible)) {
        return {ManifestAccess::read_write_with_notice, older};
    }
    return {ManifestAccess::read_write, older};
}

} // namespace jubelle::persistence
