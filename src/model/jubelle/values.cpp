// jubelle_model (T-M01-06g): per-object value checks of the Jubelle-specific
// records, as documented in jubelle_data.h (the rules that involve no other
// object; the invariants of SPEC-001 section 7 are the validator's,
// checks.cpp); the font-record rules (SPEC-001-R-219); reference tidying and
// the paste helper of these kinds.
#include "jubelle_internal.h"

#include "../attachments/values_internal.h"
#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"

#include <algorithm>
#include <numeric>
#include <tuple>

namespace jubelle::model {

namespace detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool normalised(const Rational& r) {
    return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
}

bool sorted_set(const std::vector<Id>& ids) {
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (!ids[i].is_valid() || (i > 0 && !(ids[i - 1] < ids[i]))) {
            return false;
        }
    }
    return true;
}

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0 && normalised(a.offset);
}

bool is_hex(const std::string& s, std::size_t length) {
    if (s.empty() || (length != 0 && s.size() != length)) {
        return false;
    }
    return std::all_of(s.begin(), s.end(),
                       [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// A dotted setting ID: segments of ASCII letters, digits and '_', separated
// by single dots.
bool is_setting_id(const std::string& s) {
    if (s.empty() || s.front() == '.' || s.back() == '.') {
        return false;
    }
    char previous = '.';
    for (const char c : s) {
        const bool word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                          (c >= '0' && c <= '9') || c == '_';
        if (!word && !(c == '.' && previous != '.')) {
            return false;
        }
        previous = c;
    }
    return true;
}

bool category_set_ok(CategorySet c, std::uint8_t allowed) {
    return (c.bits & static_cast<std::uint8_t>(~allowed)) == 0;
}

Result<void> check_font_reference(const FontReference& f) {
    if (f.family.empty() || (f.weight && (*f.weight < 1 || *f.weight > 1000)) ||
        (f.width && (*f.width < 1 || *f.width > 9)) || (f.instance && f.instance->empty())) {
        return bad("font reference");
    }
    return {};
}

Result<void> check_style_value(const StyleValue& value) {
    if (const auto* f = std::get_if<FontReference>(&value)) {
        return check_font_reference(*f);
    }
    if (const auto* s = std::get_if<StyleSentinel>(&value)) {
        if (!enum_le(*s, StyleSentinel::none)) {
            return bad("style value: sentinel");
        }
    }
    if (const auto* r = std::get_if<LibraryRef>(&value)) {
        if (!r->target.is_valid()) {
            return bad("style value: library reference");
        }
    }
    return {};
}

Result<void> check_range(const GenerationRange& r) {
    if (!anchor_ok(r.start) || !anchor_ok(r.end)) {
        return bad("generation range");
    }
    return {};
}

} // namespace

// --- Kinds ---------------------------------------------------------------------------------

bool is_jubelle(const ObjectData& data) noexcept {
    const auto k = static_cast<std::size_t>(kind_of(data));
    return k >= static_cast<std::size_t>(ObjectKind::link_group) && k < jubelle_object_kind_count;
}

bool has_jubelle_refs(const ObjectData& data) noexcept {
    return is_jubelle(data) || std::holds_alternative<AttachmentData>(data) ||
           std::holds_alternative<SpannerData>(data);
}

bool jubelle_ref_accepts(RefField field, ObjectKind kind) noexcept {
    switch (field) {
    case RefField::dismissal_element:
        return true;
    case RefField::own_mark_element:
        return kind == ObjectKind::event || kind == ObjectKind::note ||
               kind == ObjectKind::attachment || kind == ObjectKind::spanner;
    case RefField::style_library:
    case RefField::rule_library:
        return kind == ObjectKind::text_style || kind == ObjectKind::chord_convention;
    default:
        return false;
    }
}

void tidy_jubelle_refs(ObjectData& data) {
    if (auto* f = jubelle_if<LinkFollowerData>(data)) {
        std::vector<CorrespondenceEntry> kept;
        for (CorrespondenceEntry& e : f->correspondence) {
            e.followers.erase(std::remove(e.followers.begin(), e.followers.end(), Id()),
                              e.followers.end());
            if (e.leader.is_valid() && !e.followers.empty()) {
                kept.push_back(std::move(e));
            }
        }
        f->correspondence = std::move(kept);
        f->own_marks.erase(std::remove_if(f->own_marks.begin(), f->own_marks.end(),
                                          [](const OwnMark& m) { return !m.element.is_valid(); }),
                           f->own_marks.end());
    } else if (auto* g = jubelle_if<GenerationRecordData>(data)) {
        g->targets.erase(std::remove_if(g->targets.begin(), g->targets.end(),
                                        [](const GenerationRange& t) { return !t.staff.is_valid(); }),
                         g->targets.end());
    } else if (auto* x = jubelle_if<StemExportData>(data)) {
        for (StemGroup& group : x->groups) {
            group.components.erase(
                std::remove(group.components.begin(), group.components.end(), Id()),
                group.components.end());
        }
        x->groups.erase(std::remove_if(x->groups.begin(), x->groups.end(),
                                       [](const StemGroup& g2) { return g2.components.empty(); }),
                        x->groups.end());
    }
}

bool jubelle_pastable(const ObjectData& original, const ObjectData& rewritten) noexcept {
    if (const auto* p = jubelle_if<LinkPassageData>(rewritten)) {
        return p->staff.is_valid();
    }
    if (const auto* d = jubelle_if<DismissalData>(rewritten)) {
        return !d->elements.empty();
    }
    if (const auto* g = jubelle_if<GenerationRecordData>(rewritten)) {
        return g->melody.staff.is_valid();
    }
    if (const auto* r = jubelle_if<EngravingRuleData>(rewritten)) {
        return !(r->scope.kind == RuleScopeKind::player_group && !r->scope.group.is_valid()) &&
               !(r->scope.kind == RuleScopeKind::instrument && !r->scope.instrument.is_valid());
    }
    if (const auto* s = jubelle_if<PlaybackSetupData>(rewritten)) {
        return s->instrument.is_valid();
    }
    if (const auto* x = jubelle_if<StemExportData>(rewritten)) {
        return x->instrument.is_valid();
    }
    if (const auto* a = jubelle_if<ArticulationPlaybackData>(rewritten)) {
        const auto& was = jubelle_get<ArticulationPlaybackData>(original);
        return a->instrument.is_valid() || !was.instrument.is_valid();
    }
    if (const auto* st = jubelle_if<StyleData>(rewritten)) {
        // A library reference that could be neither kept nor copied is
        // dropped: the setting is not pasted with a dangling value.
        for (const StyleSetting& setting : st->settings) {
            if (const auto* r = std::get_if<LibraryRef>(&setting.value);
                r != nullptr && !r->target.is_valid()) {
                return false;
            }
        }
    }
    return true;
}

Result<void> check_extended_values(const JubelleData& d) {
    return std::visit([](const auto& x) { return check_jubelle_values(x); }, d.content());
}

// --- Font records (SPEC-001-R-219) ---------------------------------------------------------------

Result<void> check_font_records(const std::vector<FontRecord>& records) {
    for (std::size_t i = 0; i < records.size(); ++i) {
        const FontRecord& r = records[i];
        JM_TRY(check_font_reference(r.reference));
        if (r.roles.empty() || !enum_le(r.class_hint, FontClassHint::music_text) ||
            !enum_le(r.category, MusicFontCategory::jazz)) {
            return bad("font record: roles, class or category");
        }
        for (std::size_t j = 0; j < r.roles.size(); ++j) {
            if (!is_identifier(r.roles[j]) || (j > 0 && !(r.roles[j - 1] < r.roles[j]))) {
                return bad("font record: roles sorted, unique identifiers");
            }
        }
        if (r.face) {
            const ResolvedFace& f = *r.face;
            if (f.family.empty() || f.postscript_name.empty() || !is_hex(f.content_hash, 16) ||
                !enum_le(f.source, FontSourceKind::system)) {
                return bad("font record: face");
            }
        }
        if (i > 0 && !font_record_less(records[i - 1], r)) {
            return bad("font records: sorted by reference, unique");
        }
    }
    return {};
}

// --- Value checks ----------------------------------------------------------------------------

Result<void> check_jubelle_values(const LinkGroupData& d) {
    if (!category_set_ok(d.categories, sync_category_bits)) {
        return bad("link_group.categories");
    }
    return {};
}

Result<void> check_jubelle_values(const LinkPassageData& d) {
    if (d.voices.empty()) {
        return bad("link_passage.voices: not empty");
    }
    for (std::size_t i = 0; i < d.voices.size(); ++i) {
        if (d.voices[i] < 1 || d.voices[i] > 8 ||
            std::find(d.voices.begin(), d.voices.begin() + static_cast<std::ptrdiff_t>(i),
                      d.voices[i]) != d.voices.begin() + static_cast<std::ptrdiff_t>(i)) {
            return bad("link_passage.voices: distinct, 1-8");
        }
    }
    if (!anchor_ok(d.start) || !anchor_ok(d.end) || d.start.grace_slot != 0 ||
        d.end.grace_slot != 0) {
        return bad("link_passage: anchors");
    }
    return {};
}

Result<void> check_jubelle_values(const LinkFollowerData& d) {
    if (d.categories && !category_set_ok(*d.categories, sync_category_bits)) {
        return bad("link_follower.categories");
    }
    const PitchRelation& p = d.pitch;
    switch (p.kind) {
    case PitchRelationKind::independent:
        if (!(p.interval == SpelledInterval()) || p.steps != 0) {
            return bad("link_follower.pitch: own has no value");
        }
        break;
    case PitchRelationKind::sounding_interval:
    case PitchRelationKind::written_interval: {
        const Rational semis = p.interval.semitones();
        if (p.steps != 0 || p.interval.steps() < -28 || p.interval.steps() > 28 ||
            semis < Rational::integer(-48) || Rational::integer(48) < semis ||
            !normalised(semis)) {
            return bad("link_follower.pitch: interval within four octaves");
        }
        break;
    }
    case PitchRelationKind::scale_steps:
        if (!(p.interval == SpelledInterval()) || p.steps == 0 || p.steps < -21 ||
            p.steps > 21) {
            return bad("link_follower.pitch: scale steps");
        }
        break;
    default:
        return bad("link_follower.pitch: kind");
    }
    for (std::size_t i = 0; i < d.correspondence.size(); ++i) {
        const CorrespondenceEntry& e = d.correspondence[i];
        if (!e.leader.is_valid() || e.followers.empty() ||
            (i > 0 && !(d.correspondence[i - 1].leader < e.leader))) {
            return bad("link_follower.correspondence: sorted by leader, not empty");
        }
        for (std::size_t j = 0; j < e.followers.size(); ++j) {
            if (!e.followers[j].is_valid() ||
                std::find(e.followers.begin(), e.followers.begin() + static_cast<std::ptrdiff_t>(j),
                          e.followers[j]) != e.followers.begin() + static_cast<std::ptrdiff_t>(j)) {
                return bad("link_follower.correspondence: distinct followers");
            }
        }
    }
    for (std::size_t i = 0; i < d.own_marks.size(); ++i) {
        const OwnMark& m = d.own_marks[i];
        if (!m.element.is_valid() || m.categories.bits == 0 ||
            !category_set_ok(m.categories, own_mark_category_bits) ||
            (i > 0 && !(d.own_marks[i - 1].element < m.element))) {
            return bad("link_follower.own_marks");
        }
    }
    if (!sorted_set(d.guessed_notes)) {
        return bad("link_follower.guessed_notes: sorted set");
    }
    return {};
}

Result<void> check_jubelle_values(const TimelineMarkerData& d) {
    if (d.name.empty() || !anchor_ok(d.position) || !is_iso8601_date(d.created) ||
        (d.comment && d.comment->empty())) {
        return bad("timeline_marker");
    }
    return {};
}

Result<void> check_jubelle_values(const DismissalData& d) {
    if (!is_identifier(d.check) || d.check_version < 0 || d.elements.empty() ||
        !sorted_set(d.elements) || (d.position && !anchor_ok(*d.position)) ||
        !enum_le(d.kind, DismissalKind::dismissed) || !is_hex(d.fingerprint, 0)) {
        return bad("dismissal");
    }
    return {};
}

Result<void> check_jubelle_values(const StyleData& d) {
    for (std::size_t i = 0; i < d.settings.size(); ++i) {
        if (!is_setting_id(d.settings[i].id) ||
            (i > 0 && !(d.settings[i - 1].id < d.settings[i].id))) {
            return bad("style.settings: IDs sorted, unique, dotted");
        }
        JM_TRY(check_style_value(d.settings[i].value));
    }
    return {};
}

Result<void> check_jubelle_values(const EngravingRuleData& d) {
    const RuleScope& s = d.scope;
    if (!enum_le(s.kind, RuleScopeKind::instrument) ||
        !enum_le(s.family, InstrumentFamily::other)) {
        return bad("engraving_rule.scope: kind");
    }
    // Only the field of the scope's kind is set.
    const bool group_ok = (s.kind == RuleScopeKind::player_group) == s.group.is_valid();
    const bool type_ok = (s.kind == RuleScopeKind::instrument_type) == !s.instrument_type.empty();
    const bool instrument_ok = (s.kind == RuleScopeKind::instrument) == s.instrument.is_valid();
    const bool family_ok =
        s.kind == RuleScopeKind::family || s.family == InstrumentFamily::other;
    if (!group_ok || !type_ok || !instrument_ok || !family_ok) {
        return bad("engraving_rule.scope: fields");
    }
    if (!is_identifier(d.target) || !is_setting_id(d.setting)) {
        return bad("engraving_rule: target or setting");
    }
    JM_TRY(check_style_value(d.value));
    if (!enum_le(d.layouts.kind, LayoutScopeKind::explicit_set) ||
        (d.layouts.kind != LayoutScopeKind::explicit_set && !d.layouts.layouts.empty()) ||
        !sorted_set(d.layouts.layouts)) {
        return bad("engraving_rule.layouts");
    }
    return {};
}

Result<void> check_jubelle_values(const AppliedStyleData& d) {
    if (!enum_le(d.kind, AppliedStyleKind::style_file) || d.name.empty() ||
        d.library_id.empty() || !is_iso8601_date(d.date)) {
        return bad("applied_style");
    }
    return {};
}

Result<void> check_jubelle_values(const GenerationRecordData& d) {
    if (!is_identifier(d.technique) || !is_iso8601_date(d.created)) {
        return bad("generation_record: technique or date");
    }
    for (std::size_t i = 0; i < d.options.size(); ++i) {
        if (d.options[i].option_id.empty() ||
            (i > 0 && !(d.options[i - 1].option_id < d.options[i].option_id))) {
            return bad("generation_record.options: sorted, unique");
        }
        if (const auto* r = std::get_if<Rational>(&d.options[i].value); r && !normalised(*r)) {
            return bad("generation_record.options: rational");
        }
    }
    JM_TRY(check_range(d.melody));
    for (const GenerationRange& t : d.targets) {
        JM_TRY(check_range(t));
    }
    if (!sorted_set(d.chord_sources)) {
        return bad("generation_record.chord_sources: sorted set");
    }
    return {};
}

Result<void> check_jubelle_values(const PlaybackSetupData& d) {
    const SoundSource& s = d.source;
    if (!enum_le(s.kind, SoundSourceKind::plugin) ||
        (s.kind == SoundSourceKind::none) != s.id.empty()) {
        return bad("playback_setup.source");
    }
    const bool soundfont = s.kind == SoundSourceKind::soundfont;
    if ((s.bank.has_value() || s.program.has_value()) && !soundfont) {
        return bad("playback_setup.source: bank and program for SoundFonts only");
    }
    if ((s.bank && (*s.bank < 0 || *s.bank > 16383)) ||
        (s.program && (*s.program < 0 || *s.program > 127))) {
        return bad("playback_setup.source: bank or program");
    }
    if (d.plugin_state &&
        (s.kind != SoundSourceKind::plugin || d.plugin_state->plugin.empty())) {
        return bad("playback_setup.plugin_state: plug-in sources only");
    }
    const MixerState& m = d.mixer;
    if (!normalised(m.volume) || !normalised(m.pan) || m.pan < Rational::integer(-1) ||
        Rational::integer(1) < m.pan || !normalised(d.trim)) {
        return bad("playback_setup.mixer");
    }
    for (std::size_t i = 0; i < m.sends.size(); ++i) {
        if (!is_identifier(m.sends[i].bus) || !normalised(m.sends[i].level) ||
            (i > 0 && !(m.sends[i - 1].bus < m.sends[i].bus))) {
            return bad("playback_setup.mixer.sends");
        }
    }
    if ((d.bend_range && (*d.bend_range < 1 || *d.bend_range > 48)) ||
        (d.keyswitch_map && !is_identifier(*d.keyswitch_map))) {
        return bad("playback_setup: bend range or key-switch map");
    }
    return {};
}

Result<void> check_jubelle_values(const StemExportData& d) {
    for (std::size_t i = 0; i < d.groups.size(); ++i) {
        const StemGroup& g = d.groups[i];
        if (g.name.empty() || g.components.empty()) {
            return bad("stem_export.groups: name and components");
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (d.groups[j].name == g.name) {
                return bad("stem_export.groups: names unique");
            }
        }
        for (const Id c : g.components) {
            if (!c.is_valid()) {
                return bad("stem_export.groups: component");
            }
        }
    }
    return {};
}

Result<void> check_jubelle_values(const ArticulationPlaybackData& d) {
    for (std::size_t i = 0; i < d.blocks.size(); ++i) {
        const ArticulationOverrideBlock& b = d.blocks[i];
        if (!is_identifier(b.articulation) ||
            (i > 0 && !(d.blocks[i - 1].articulation < b.articulation))) {
            return bad("articulation_playback.blocks: kinds sorted, unique");
        }
        for (std::size_t j = 0; j < b.parameters.size(); ++j) {
            if (!is_identifier(b.parameters[j].id) || !normalised(b.parameters[j].value) ||
                (j > 0 && !(b.parameters[j - 1].id < b.parameters[j].id))) {
                return bad("articulation_playback.blocks: parameters sorted, unique");
            }
        }
    }
    const bool score_level = !d.instrument.is_valid();
    if ((score_level && d.dynamic_trim) || (!score_level && !d.dynamic_levels.empty())) {
        return bad("articulation_playback: table at score level, trim at instrument level");
    }
    if (d.dynamic_trim && !normalised(*d.dynamic_trim)) {
        return bad("articulation_playback.dynamic_trim");
    }
    for (std::size_t i = 0; i < d.dynamic_levels.size(); ++i) {
        const DynamicLevel& l = d.dynamic_levels[i];
        if (!enum_le(l.family, InstrumentFamily::other) || !is_identifier(l.dynamic) ||
            !normalised(l.decibels)) {
            return bad("articulation_playback.dynamic_levels");
        }
        if (i > 0) {
            const DynamicLevel& p = d.dynamic_levels[i - 1];
            if (!(std::tie(p.family, p.dynamic) < std::tie(l.family, l.dynamic))) {
                return bad("articulation_playback.dynamic_levels: sorted, unique");
            }
        }
    }
    return {};
}

} // namespace detail

// --- Public (jubelle.h) ----------------------------------------------------------------------

// JubelleData (jubelle_data.h): compiled here once.
JubelleData::JubelleData() : content_(make(JubelleContent(LinkGroupData{}))) {}

std::shared_ptr<JubelleContent> JubelleData::make(JubelleContent&& content) {
    return std::make_shared<JubelleContent>(std::move(content));
}

JubelleContent& JubelleData::mutable_content() {
    if (content_.use_count() > 1) {
        content_ = std::make_shared<JubelleContent>(*content_);
    }
    return *content_;
}

JubelleValue::JubelleValue() : value_(make(JubelleValueContent(CategorySet{}))) {}

std::shared_ptr<const JubelleValueContent> JubelleValue::make(JubelleValueContent&& content) {
    return std::make_shared<const JubelleValueContent>(std::move(content));
}

bool operator==(const JubelleValue& a, const JubelleValue& b) noexcept {
    return a.value_ == b.value_ || *a.value_ == *b.value_;
}

bool operator==(const JubelleData& a, const JubelleData& b) noexcept {
    return a.content_ == b.content_ || *a.content_ == *b.content_;
}

bool font_record_less(const FontRecord& a, const FontRecord& b) noexcept {
    const FontReference& x = a.reference;
    const FontReference& y = b.reference;
    return std::tie(x.family, x.weight, x.italic, x.width, x.instance) <
           std::tie(y.family, y.weight, y.italic, y.width, y.instance);
}

core::Result<std::vector<FontRecord>> refresh_font_records(const std::vector<FontRecord>& old,
                                                           const std::vector<FontRecord>& now) noexcept {
    return detail::guarded<core::Result<std::vector<FontRecord>>>(
        "refresh_font_records", [&]() -> core::Result<std::vector<FontRecord>> {
            std::vector<FontRecord> out;
            out.reserve(now.size());
            for (const FontRecord& r : now) {
                const auto previous =
                    std::find_if(old.begin(), old.end(), [&](const FontRecord& o) {
                        return o.reference == r.reference;
                    });
                // SPEC-031-R-116: a reference missing at this save keeps its
                // previous record unchanged.
                if (!r.face && previous != old.end()) {
                    out.push_back(*previous);
                } else {
                    out.push_back(r);
                }
            }
            std::sort(out.begin(), out.end(), font_record_less);
            JM_TRY(detail::check_font_records(out));
            return out;
        });
}

} // namespace jubelle::model
