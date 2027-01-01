#pragma once
#include "jubelle/fonts/fonts.h"
#include <span>

namespace jubelle::fonts {
struct CheckedText {
    std::u32string content;
    std::vector<std::size_t> replacements;
};
std::optional<CheckedText> check_text(std::u32string_view text,bool importing);

enum class Align { left, centre, right, start, end, justified };
struct Aligned {
    std::int64_t origin{};
    std::vector<std::int64_t> extra;
};
std::optional<Aligned> align_line(std::u32string_view visual,int available,int measured,
                                  Align mode,bool rtl,bool last);
struct MeasuredLine {
    std::size_t begin, length;
    TextMetrics metrics;
};
std::optional<std::vector<MeasuredLine>> measure_lines(const TextMeasurer&,const TextStyle&,
                                                      std::u32string_view);

struct FaceInfo {
    std::string family, subfamily, postscript, version, metadataVersion, coverage;
    bool bundled{};
    bool operator==(const FaceInfo&) const = default;
};
struct Stamp {
    Reference request;
    std::vector<std::string> roles;
    std::string classHint, category;
    std::optional<FaceInfo> resolved;
    std::string hashPrefix;
    bool operator==(const Stamp&) const = default;
};
struct Resolution {
    Stamp save;
    bool missing{}, changed{};
    std::string standIn;
};
// Caller supplies the selected exact face only. A substitute cannot replace
// a prior save stamp. These values never participate in score matching.
Resolution record(const Reference&,std::vector<std::string> roles,std::string classHint,
                  std::string category,const std::optional<std::pair<FaceKey,FaceInfo>>& exact,
                  std::string standIn,const Stamp* previous);

struct Entry {
    Hit hit;
    std::optional<ResolvedMetrics> metrics;
    std::vector<ResolvedMetrics> components;
};
struct DrawingFace {
    const Face& face;
    std::unordered_map<std::uint32_t,Metrics> outlines;
    Metrics defaults;
};
struct Location { std::string instrument; unsigned bar; };
struct Use { std::string name; Location where; };
struct Issue {
    std::string symbol;
    Source source;
    std::vector<Location> locations;
};
// Build once per immutable combination of faces, style and geometry inputs.
// Entries contain values only and remain valid after releasing the inputs.
class Catalogue {
    std::unordered_map<std::string,Entry> entries;
public:
    Catalogue(const Registry&,const DrawingFace&,const DrawingFace*,const DrawingFace*,
              std::string_view style,std::span<const std::string> names);
    const Entry* find(const std::string&) const;
    // An uncached request requires a new catalogue, never a missing-glyph warning.
    std::optional<std::vector<Issue>> report(std::span<const Use>) const;
};
}
