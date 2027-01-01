#pragma once
#include "jubelle/core/rational.h"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace jubelle::fonts {
using core::Rational;
using Code = char32_t;
using Axes = std::map<std::uint32_t, std::int32_t>; // tag -> 16.16
struct FaceKey {
    std::array<std::uint8_t,32> sha256{};
    std::uint32_t index{};
    std::variant<std::monostate, std::uint32_t, Axes> instance;
    bool operator==(const FaceKey&) const = default;
};
struct Reference {
    std::string family;
    std::optional<unsigned> weight, width;
    std::optional<bool> italic;
    std::optional<std::string> instance;
    bool operator==(const Reference&) const = default;
};
struct TextStyle { Reference face; Rational points; };
struct TextMetrics { Rational advance, ascent, descent; }; // points, positive distances
struct TextMeasurer {
    virtual ~TextMeasurer() = default;
    virtual std::optional<TextMetrics> measure(const TextStyle&, std::u32string_view) const = 0;
};
struct Point {
    Rational x, y; // staff spaces, y up
    Point page_offset() const { return {x, y.negated()}; }
};
struct Box { Point sw, ne; };
struct Metrics {
    std::optional<Box> box;
    std::optional<Rational> advance;
    std::map<std::string,Point> anchors;
};
struct Symbol { Code standard{}, alternate{}; };
using Symbols = std::unordered_map<std::string,Symbol>;
struct Tables {
    Symbols symbols;
    std::unordered_map<Code,std::string> inverse;
    std::unordered_map<std::string,std::string> range_of;
    std::unordered_map<std::string,std::vector<std::string>> ranges, classes, classes_of;
    void add(const std::string& name, Code cp, Code alt) {
        symbols.emplace(name,Symbol{cp,alt});
        inverse.emplace(cp,name);
    }
    void range(const std::string& tag, const std::string& name) {
        ranges[tag].push_back(name);
        range_of.emplace(name,tag);
    }
    void classify(const std::string& tag, const std::string& name) {
        classes[tag].push_back(name);
        classes_of[name].push_back(tag);
    }
};
struct Variant { std::string name; Code code{}; };
struct Set {
    std::string type, description;
    std::unordered_map<std::string,Variant> variants;
};
struct Metadata {
    std::string family, version;
    std::map<std::string,Rational> defaults;
    std::vector<std::string> text_families, issues;
    std::unordered_map<std::string,Metrics> metrics;
    std::unordered_map<std::string,Code> optional, ligatures, alternates;
    std::unordered_map<std::string,std::vector<std::string>> components, classes, alternate_names;
    std::map<std::string,Set> sets;
};
enum class Error { syntax, limit, name, version, structure };
using ParseResult = std::variant<Metadata,Error>;
ParseResult read_metadata(std::string_view json, std::string_view family, std::string_view version = {});
struct Face {
    FaceKey key;
    Metadata metadata;
    std::unordered_map<Code,std::uint32_t> cmap;
};
enum class Source { primary, fallback, reference, missing };
enum class MetricSource { metadata, outline, defaults, absent };
struct ResolvedMetrics {
    Metrics values;
    MetricSource box = MetricSource::absent, advance = MetricSource::absent;
    std::map<std::string,MetricSource> anchors;
};
struct PlacedGlyph {
    std::string name;
    Code code;
    std::uint32_t glyph;
    Rational x, advance;
};
struct Hit {
    Source source = Source::missing;
    std::optional<FaceKey> face;
    std::string requested, resolved;
    Code code{};
    std::uint32_t glyph{};
    bool equivalent{};
    // A composite has no single glyph. All placements use this hit's face.
    std::vector<PlacedGlyph> components{};
    Rational total_advance{};
};
// Supply metrics for the drawing face, never the requested face on fallback.
std::optional<ResolvedMetrics> resolve_metrics(const Hit&, const Face&, const Metrics& outline,
                                               const Metrics& defaults);
struct Registry {
    Symbols symbols;
    std::unordered_map<std::string,std::vector<std::string>> equivalents;
    std::unordered_map<std::string,std::vector<std::string>> components;
    Hit lookup(const std::string& name, const Face& primary, const Face* fallback = nullptr,
               const Face* reference = nullptr, std::string_view style = {}) const;
private:
    Hit lookup_impl(const std::string&, const Face&, const Face*, const Face*,
                    std::string_view, bool expand) const;
};
} // namespace jubelle::fonts
