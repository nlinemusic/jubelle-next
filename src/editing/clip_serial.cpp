// Fragment serialisation (SPEC-021-R-107, R-016; SPEC-010-R-31, R-37),
// T-M02-06: a deterministic, versioned package whose deserialisation gives
// back an equal fragment (round-trip exact).
#include "clip_codec.h"
#include "clip_internal.h"

#include <algorithm>
#include <charconv>
#include <exception>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace jubelle::editing::clip {

using codec::Json;
using model::Object;
using model::Subtree;
using codec::Malformed;

namespace {

constexpr const char* fragment_member = "fragment/fragment.json";
constexpr const char* provenance_member = "fragment/provenance.json";
constexpr const char* text_magic = "jubelle-fragment-package";

// The features a version-1 reader knows (SPEC-010-R-37: an unknown one is
// refused). None are used yet.
const std::vector<std::string>& known_features() {
    static const std::vector<std::string> v;
    return v;
}

const char* role_name(PieceRole r) {
    switch (r) {
    case PieceRole::voice_item: return "voiceItem";
    case PieceRole::fill: return "fill";
    case PieceRole::staff_item: return "staffItem";
    case PieceRole::system_item: return "systemItem";
    case PieceRole::spanner: return "spanner";
    case PieceRole::marking: return "marking";
    }
    return "";
}

PieceRole role_of(const std::string& name) {
    for (PieceRole r : {PieceRole::voice_item, PieceRole::fill, PieceRole::staff_item, PieceRole::system_item, PieceRole::spanner,
                        PieceRole::marking})
        if (name == role_name(r)) return r;
    throw Malformed{};
}

struct Writer {
    std::string out;
    bool first = true;
    void open(char c) {
        out += c;
        first = true;
    }
    void close(char c) {
        out += c;
        first = false;
    }
    void key(const char* k) {
        if (!first) out += ',';
        first = false;
        codec::put_string(out, k);
        out += ':';
    }
    template <class T>
    void field(const char* k, const T& v) {
        key(k);
        codec::put(out, v);
    }
    void raw(const char* k, const std::string& v) {
        key(k);
        out += v;
    }
};

std::string subtree_json(const Subtree& tree) {
    std::string s;
    codec::put(s, tree);
    return s;
}

void header(Writer& w) {
    w.field("formatVersion", fragment_format_version);
    w.field("features", known_features());
}

void check_header(const Json& j) {
    const std::int64_t version = codec::get_int(j.at("formatVersion"));
    std::vector<std::string> features;
    codec::get(j.at("features"), features);
    if (version > fragment_format_version) throw Refusal::newer_version;
    for (const std::string& f : features)
        if (std::find(known_features().begin(), known_features().end(), f) == known_features().end()) throw Refusal::newer_version;
    if (version < 1) throw Malformed{};
}

// A decoded subtree must be one: every object after the first owned by an
// earlier one, child lists naming exactly the subtree's objects.
void check_subtree(const Subtree& tree) {
    if (tree.empty()) throw Malformed{};
    std::set<Id> seen;
    std::map<Id, std::vector<Id>> listed;
    for (std::size_t i = 0; i < tree.size(); ++i) {
        const Object& o = tree[i];
        if (!o.id.is_valid() || !seen.insert(o.id).second) throw Malformed{};
        if (i > 0 && !seen.count(o.parent)) throw Malformed{};
        if (o.kind() == model::ObjectKind::link_group || static_cast<std::size_t>(o.kind()) >= model::layout_object_kind_count) throw Malformed{};
        for (model::Slot slot : model::slots_of(o.kind()))
            for (Id c : *model::children_of(o.data, slot)) listed[o.id].push_back(c);
    }
    std::size_t children = 0;
    for (const auto& [owner, list] : listed)
        for (Id c : list) {
            ++children;
            const auto it = std::find_if(tree.begin(), tree.end(), [&](const Object& o) { return o.id == c; });
            if (it == tree.end() || it->parent != owner) throw Malformed{};
        }
    if (children + 1 != tree.size()) throw Malformed{};
}

} // namespace

core::Result<Package> serialise(const Fragment& f) noexcept {
    try {
        Package p;
        {
            Writer w;
            w.open('{');
            header(w);
            w.key("subtrees");
            w.out += '[';
            for (std::size_t i = 0; i < f.pieces.size(); ++i) {
                if (i) w.out += ',';
                w.out += subtree_json(f.pieces[i].tree);
            }
            w.out += ']';
            w.close('}');
            p.members[fragment_member] = std::move(w.out);
        }
        {
            Writer w;
            w.open('{');
            header(w);
            w.key("source");
            w.open('{');
            w.field("document", f.provenance.document);
            w.field("formatVersion", fragment_format_version);
            w.close('}');
            w.key("library");
            w.out += '[';
            for (std::size_t i = 0; i < f.library.size(); ++i) {
                if (i) w.out += ',';
                w.out += subtree_json(f.library[i]);
            }
            w.out += ']';
            w.key("editing");
            w.open('{');
            w.field("kind", std::string(f.kind == FragmentKind::range ? "range" : "list"));
            w.field("duration", f.duration);
            w.field("markingsOnly", f.markings_only);
            w.key("staves");
            w.out += '[';
            for (std::size_t i = 0; i < f.staves.size(); ++i) {
                const FragmentStaff& s = f.staves[i];
                if (i) w.out += ',';
                w.open('{');
                w.field("offset", s.offset);
                w.field("instrumentType", s.instrument_type);
                w.field("transposition", s.transposition);
                w.field("staffType", s.staff_type);
                w.field("drumKit", s.drum_kit);
                w.field("voices", s.voices);
                w.field("sourceStaff", s.source_staff);
                w.close('}');
            }
            w.out += ']';
            w.key("pieces");
            w.out += '[';
            for (std::size_t i = 0; i < f.pieces.size(); ++i) {
                const Piece& pc = f.pieces[i];
                if (i) w.out += ',';
                w.open('{');
                w.field("role", std::string(role_name(pc.role)));
                w.field("staff", static_cast<std::uint64_t>(pc.staff));
                w.field("voice", pc.voice);
                w.field("onset", pc.onset);
                w.field("length", pc.length);
                w.field("times", pc.times);
                w.field("space", pc.space);
                w.field("onNote", pc.on_note);
                w.field("tieOut", pc.tie_out);
                w.close('}');
            }
            w.out += ']';
            w.key("provenance");
            w.open('{');
            w.field("flow", f.provenance.flow);
            w.field("startBar", f.provenance.start_bar);
            w.field("startOffset", f.provenance.start_offset);
            w.field("start", f.provenance.start);
            w.field("meters", f.provenance.meters);
            w.field("keys", f.provenance.keys);
            w.close('}');
            w.close('}');
            w.close('}');
            p.members[provenance_member] = std::move(w.out);
        }
        return p;
    } catch (const codec::Unsupported&) {
        return core::fail(core::ErrorCode::model_unsupported);
    } catch (const std::bad_alloc&) {
        return core::fail(core::ErrorCode::memory_nomem);
    }
}

core::Result<Fragment, Refusal> deserialise(const Package& package) noexcept {
    try {
        auto fm = package.members.find(fragment_member);
        auto pm = package.members.find(provenance_member);
        if (fm == package.members.end() || pm == package.members.end()) return core::Unexpected<Refusal>(Refusal::malformed);
        const Json fj = codec::parse(fm->second);
        const Json pj = codec::parse(pm->second);
        check_header(fj);
        check_header(pj);
        Fragment f;
        std::vector<Subtree> trees;
        codec::get(fj.at("subtrees"), trees);
        codec::get(pj.at("library"), f.library);
        for (const Subtree& lib : f.library) {
            check_subtree(lib);
            if (!model::slot_is_root(lib.front().slot)) throw Malformed{};
        }
        codec::get(pj.at("source").at("document"), f.provenance.document);
        const Json& e = pj.at("editing");
        const std::string kind = codec::get_text(e.at("kind"));
        if (kind == "range") f.kind = FragmentKind::range;
        else if (kind == "list") f.kind = FragmentKind::list;
        else throw Malformed{};
        codec::get(e.at("duration"), f.duration);
        codec::get(e.at("markingsOnly"), f.markings_only);
        if (f.duration.sign() < 0) throw Malformed{};
        for (const Json& sj : codec::get_array(e.at("staves"))) {
            FragmentStaff s;
            codec::get(sj.at("offset"), s.offset);
            codec::get(sj.at("instrumentType"), s.instrument_type);
            codec::get(sj.at("transposition"), s.transposition);
            codec::get(sj.at("staffType"), s.staff_type);
            codec::get(sj.at("drumKit"), s.drum_kit);
            codec::get(sj.at("voices"), s.voices);
            codec::get(sj.at("sourceStaff"), s.source_staff);
            for (std::int64_t v : s.voices)
                if (v < 1 || v > 8) throw Malformed{};
            f.staves.push_back(std::move(s));
        }
        const auto& pieces = codec::get_array(e.at("pieces"));
        if (pieces.size() != trees.size()) throw Malformed{};
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            const Json& x = pieces[i];
            Piece p;
            p.role = role_of(codec::get_text(x.at("role")));
            std::uint64_t staff = 0;
            codec::get(x.at("staff"), staff);
            p.staff = static_cast<std::size_t>(staff);
            codec::get(x.at("voice"), p.voice);
            codec::get(x.at("onset"), p.onset);
            codec::get(x.at("length"), p.length);
            codec::get(x.at("times"), p.times);
            codec::get(x.at("space"), p.space);
            codec::get(x.at("onNote"), p.on_note);
            codec::get(x.at("tieOut"), p.tie_out);
            p.tree = std::move(trees[i]);
            const bool needs_staff = p.role != PieceRole::system_item;
            if ((needs_staff && p.staff >= f.staves.size()) || p.onset.sign() < 0 || p.length.sign() < 0) throw Malformed{};
            if (p.role == PieceRole::fill) {
                if (!p.tree.empty()) throw Malformed{};
            } else {
                check_subtree(p.tree);
            }
            if ((p.role == PieceRole::voice_item || p.role == PieceRole::fill || p.role == PieceRole::marking) && (p.voice < 1 || p.voice > 8))
                throw Malformed{};
            for (Id n : p.tie_out)
                if (std::none_of(p.tree.begin(), p.tree.end(), [&](const Object& o) { return o.id == n && o.get_if<model::NoteData>(); }))
                    throw Malformed{};
            f.pieces.push_back(std::move(p));
        }
        const Json& pv = e.at("provenance");
        codec::get(pv.at("flow"), f.provenance.flow);
        codec::get(pv.at("startBar"), f.provenance.start_bar);
        codec::get(pv.at("startOffset"), f.provenance.start_offset);
        codec::get(pv.at("start"), f.provenance.start);
        codec::get(pv.at("meters"), f.provenance.meters);
        codec::get(pv.at("keys"), f.provenance.keys);
        return f;
    } catch (Refusal r) {
        return core::Unexpected<Refusal>(r);
    } catch (const Malformed&) {
        return core::Unexpected<Refusal>(Refusal::malformed);
    } catch (const codec::Unsupported&) {
        return core::Unexpected<Refusal>(Refusal::malformed);
    } catch (const std::bad_alloc&) {
        return core::Unexpected<Refusal>(Refusal::malformed);
    } catch (const std::exception&) {
        return core::Unexpected<Refusal>(Refusal::malformed);
    }
}

std::string to_text(const Package& package) {
    std::string out = text_magic;
    out += '\n';
    for (const auto& [name, bytes] : package.members) {
        out += name;
        out += '\t';
        out += std::to_string(bytes.size());
        out += '\n';
        out += bytes;
        out += '\n';
    }
    return out;
}

std::optional<Package> from_text(const std::string& text) {
    const std::string magic = std::string(text_magic) + "\n";
    if (text.compare(0, magic.size(), magic) != 0) return std::nullopt;
    Package p;
    std::size_t at = magic.size();
    while (at < text.size()) {
        const std::size_t tab = text.find('\t', at);
        const std::size_t nl = tab == std::string::npos ? tab : text.find('\n', tab);
        if (nl == std::string::npos) return std::nullopt;
        const std::string name = text.substr(at, tab - at);
        std::uint64_t size = 0;
        const std::string digits = text.substr(tab + 1, nl - tab - 1);
        auto r = std::from_chars(digits.data(), digits.data() + digits.size(), size);
        if (r.ec != std::errc() || r.ptr != digits.data() + digits.size()) return std::nullopt;
        if (nl + 1 + size + 1 > text.size() || text[nl + 1 + size] != '\n') return std::nullopt;
        if (!p.members.emplace(name, text.substr(nl + 1, size)).second) return std::nullopt;
        at = nl + 1 + size + 1;
    }
    return p;
}

std::string refusal_message(Refusal refusal) {
    if (refusal == Refusal::newer_version) return "This music was copied from a newer Jubelle; update to paste it.";
    return "This music can't be pasted: the copied data is damaged. Copy it again.";
}

std::string past_end_message(const CommandFailure& failure) {
    std::string where;
    if (failure.location) {
        const auto place = describe(*failure.location);
        if (!place.empty()) where = " (" + place + ")";
    }
    return "The music doesn't fit before the end of the score" + where + ". Choose 'Add bars and paste' to add the bars it needs.";
}

} // namespace jubelle::editing::clip
