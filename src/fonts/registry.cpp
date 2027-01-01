#include "jubelle/fonts/fonts.h"
#include <utility>

namespace jubelle::fonts {
std::optional<ResolvedMetrics> resolve_metrics(const Hit& hit, const Face& face,
                                               const Metrics& outline, const Metrics& defaults) {
    if (!hit.components.empty() || !hit.face || *hit.face != face.key) return {};
    ResolvedMetrics out;
    const auto fill = [&](const Metrics& source, MetricSource provenance) {
        if (!out.values.box && source.box) {
            out.values.box = source.box;
            out.box = provenance;
        }
        if (!out.values.advance && source.advance) {
            out.values.advance = source.advance;
            out.advance = provenance;
        }
        for (const auto& [name,point] : source.anchors)
            if (out.values.anchors.emplace(name,point).second) out.anchors.emplace(name,provenance);
    };
    const auto found = face.metadata.metrics.find(hit.resolved);
    if (found != face.metadata.metrics.end()) fill(found->second,MetricSource::metadata);
    fill(outline,MetricSource::outline);
    fill(defaults,MetricSource::defaults);
    return out;
}

Hit Registry::lookup(const std::string& name, const Face& primary, const Face* fallback,
                     const Face* reference, std::string_view style) const {
    return lookup_impl(name, primary, fallback, reference, style, true);
}

Hit Registry::lookup_impl(const std::string& name, const Face& primary, const Face* fallback,
                          const Face* reference, std::string_view style, bool expand) const {
    Hit hit;
    hit.requested = name;
    const std::array<const Face*,3> faces{&primary, fallback, reference};
    for (std::size_t i = 0; i < faces.size(); ++i) {
        const auto* face = faces[i];
        if (!face) continue;
        const auto& meta = face->metadata;
        auto attempt = [&](const std::string& resolved, Code code, bool equivalent) {
            if (!code) return false;
            auto glyph = face->cmap.find(code);
            if (glyph == face->cmap.end() || !glyph->second) return false;
            hit = {static_cast<Source>(i), face->key, name, resolved, code, glyph->second, equivalent};
            return true;
        };
        if (!style.empty() && !primary.metadata.alternates.contains(name) && !meta.alternates.contains(name)) {
            for (const auto& [tag,set] : meta.sets) {
                if (set.type != style) continue;
                auto v = set.variants.find(name);
                if (v == set.variants.end()) continue;
                if (attempt(v->second.name, v->second.code, false)) return hit;
                break; // lowest matching tag wins
            }
        }
        auto direct = [&](const std::string& n, bool equivalent) {
            for (auto table : {&meta.ligatures, &meta.optional, &meta.alternates}) {
                auto code = table->find(n);
                if (code != table->end() && attempt(n, code->second, equivalent)) return true;
            }
            auto symbol = symbols.find(n);
            return symbol != symbols.end() && (attempt(n, symbol->second.standard, equivalent) ||
                                               attempt(n, symbol->second.alternate, equivalent));
        };
        if (direct(name, false)) return hit;
        if (expand) {
            // Borrow only names from the fallback. Never mix fonts within a run.
            const auto compose = [&](const auto& table) {
                const auto found = table.find(name);
                if (found == table.end() || found->second.size() < 2) return false;
                Hit run;
                run.source = static_cast<Source>(i);
                run.face = face->key;
                run.requested = run.resolved = name;
                for (const auto& part : found->second) {
                    if (part == name) return false;
                    const auto one = lookup_impl(part, *face, nullptr, nullptr, style, false);
                    if (!one.glyph) return false;
                    const auto metric = meta.metrics.find(one.resolved);
                    if (metric == meta.metrics.end() || !metric->second.advance) return false;
                    const auto width = *metric->second.advance;
                    const auto end = run.total_advance.add(width);
                    if (width.sign() < 0 || !end) return false;
                    run.components.push_back({one.resolved, one.code, one.glyph, run.total_advance, width});
                    run.total_advance = *end;
                }
                hit = std::move(run);
                return true;
            };
            if (compose(components) || (fallback && compose(fallback->metadata.components)))
                return hit;
        }
        auto options = equivalents.find(name);
        if (options != equivalents.end())
            for (const auto& n : options->second) if (direct(n, true)) return hit;
    }
    return hit;
}
} // namespace jubelle::fonts
