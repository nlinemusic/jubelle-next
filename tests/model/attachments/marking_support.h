// Test support for attachments and spanners (T-M01-06d): builds them through
// the primitives on top of the time and content support of T-M01-06c
// (tests/model/time/time_support.h, used unchanged).
#pragma once

#include "../time/time_support.h"
#include "jubelle/model/attachments.h"
#include "jubelle/model/spanners.h"

#include <optional>
#include <string>
#include <vector>

namespace jm_test {

inline TextRun run(const std::string& text) {
    TextRun r;
    r.value = text;
    return r;
}

inline AttachmentData att(AttachmentContent content, Anchor position = {},
                          std::optional<std::int64_t> voice = std::nullopt) {
    AttachmentData d;
    d.content = std::move(content);
    d.position = position;
    d.voice = voice;
    return d;
}

inline SpannerEnds time_ends(Anchor start, Anchor end) {
    SpannerEnds e;
    e.kind = AnchorKind::time;
    e.start.position = start;
    e.end.position = end;
    return e;
}
inline SpannerEnds note_ends(Id start, Id end) {
    SpannerEnds e;
    e.kind = AnchorKind::note;
    e.start.element = start;
    e.end.element = end;
    return e;
}
inline SpannerEnds event_ends(Id start, Id end) {
    SpannerEnds e;
    e.kind = AnchorKind::event;
    e.start.element = start;
    e.end.element = end;
    return e;
}

inline SpannerData spanner_data(SpannerContent content, SpannerEnds ends, SpannerScope scope,
                                Id staff = Id(), std::optional<std::int64_t> voice = std::nullopt) {
    SpannerData d;
    d.content = std::move(content);
    d.ends = ends;
    d.scope = scope;
    d.staff = staff;
    d.voice = voice;
    return d;
}

// A Doc with helpers that add attachments and spanners.
class MarkDoc : public Doc {
public:
    MarkDoc() = default;
    explicit MarkDoc(Score s) : Doc(std::move(s)) {}

    // The primitive that creates `data` in owner.slot (IDs allocated first).
    CreatePrimitive create_in(Id owner, Slot slot, ObjectData data) {
        const Id id = allocate(1);
        const std::size_t at = score.children(owner, slot).size();
        return CreatePrimitive{owner, slot, at, {Object{id, owner, slot, std::move(data)}}};
    }

    // Adds an attachment to a note or an event.
    Id attach(Id host, AttachmentData d) {
        const Object* h = score.find(host);
        REQUIRE(h != nullptr);
        const Slot slot =
            h->kind() == ObjectKind::note ? Slot::note_attachments : Slot::event_attachments;
        CreatePrimitive c = create_in(host, slot, std::move(d));
        const Id id = c.subtree.front().id;
        apply(std::move(c));
        return id;
    }
    Id attach(Id host, AttachmentContent c) { return attach(host, att(std::move(c))); }

    // Adds a staff-position attachment.
    Id staff_attach(Id flow, Id staff, Anchor at, AttachmentContent content,
                    std::optional<std::int64_t> voice = std::nullopt) {
        const Id tl = timeline(flow, staff);
        CreatePrimitive c = create_in(tl, Slot::timeline_attachments, att(std::move(content), at, voice));
        const Id id = c.subtree.front().id;
        apply(std::move(c));
        return id;
    }

    // Adds a system-position attachment.
    Id system_attach(Id flow, Anchor at, AttachmentContent content) {
        CreatePrimitive c = create_in(flow, Slot::flow_attachments, att(std::move(content), at));
        const Id id = c.subtree.front().id;
        apply(std::move(c));
        return id;
    }

    // Adds a spanner to the flow.
    Id span(Id flow, SpannerData d) {
        CreatePrimitive c = create_in(flow, Slot::flow_spanners, std::move(d));
        const Id id = c.subtree.front().id;
        apply(std::move(c));
        return id;
    }

    // Tries a primitive; true if it applied (and keeps the result).
    bool try_apply(const Primitive& p) {
        auto next = apply_primitive(score, p);
        if (!next) {
            return false;
        }
        score = std::move(next).value();
        log.push_back(p);
        return true;
    }

    // The error code of a primitive that must fail.
    ErrorCode fails_with(const Primitive& p) {
        auto next = apply_primitive(score, p);
        REQUIRE_FALSE(next.has_value());
        return next.error().code();
    }

    template <class T>
    const T& content_of(Id attachment) const {
        return std::get<T>(std::get<AttachmentData>(score.find(attachment)->data).content);
    }
    const SpannerData& spanner_of(Id id) const { return std::get<SpannerData>(score.find(id)->data); }
};

// A score with two players: "Flute" (one standard staff) and "Piano" (two
// standard staves), one flow of four 4/4 bars, valid under the full
// validator.
struct MarkFixture {
    MarkDoc d;
    Id flute, piano, flute_inst, piano_inst, flute_staff, upper, lower, flow;

    MarkFixture() {
        flute = d.add_player("Flute");
        piano = d.add_player("Piano");
        flute_inst = d.first_instrument(flute);
        piano_inst = d.first_instrument(piano);
        flute_staff = d.first_staff(flute_inst);
        upper = d.first_staff(piano_inst);
        lower = d.add_staff(piano_inst);
        flow = d.flow({flute, piano}, 4);
        REQUIRE(validate_all(d.score).has_value());
    }
    Id bar(std::size_t i) const { return d.bar(flow, i); }
    Anchor at(std::size_t bar_index, Rational offset = Rational(), std::int32_t grace = 0) const {
        return Anchor{bar(bar_index), offset, grace};
    }
    // Fills a staff's bar with four quarter notes (C5 D5 E5 F5); returns the
    // events.
    std::vector<Id> quarters(Id staff, std::size_t bar_index, std::int64_t voice = 1) {
        return d.fill(flow, staff, bar(bar_index),
                      {chord(nv(quarter), {pitch(Letter::C, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::D, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::E, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::F, 0, 5)})},
                      voice);
    }
    Id note_of(Id event) const { return d.notes(event).front(); }
};

// The error code of a value check (Create of an attachment or spanner with
// these data in a fresh copy of the fixture's document).
inline ErrorCode create_error(MarkDoc& d, Id owner, Slot slot, ObjectData data) {
    MarkDoc copy(d.score);
    return copy.fails_with(copy.create_in(owner, slot, std::move(data)));
}

// True if a Create of these data in owner.slot applies.
inline bool creates(const MarkDoc& d, Id owner, Slot slot, ObjectData data) {
    MarkDoc copy(d.score);
    return copy.try_apply(copy.create_in(owner, slot, std::move(data)));
}

} // namespace jm_test
