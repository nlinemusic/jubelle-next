// Step names and menu entries (SPEC-020-R-14 to R-16).
#include "jubelle/editing/step_name.h"
#include "jubelle/editing/selection.h"

namespace jubelle::editing {

std::string diagnostic_form(const StepName& name) {
    std::string text = name.key;
    bool first = true;
    for (const auto& param : name.params) {
        if (param.content) continue; // SPEC-020-R-16: never in diagnostics
        text += first ? "{" : ", ";
        first = false;
        text += param.name;
        text += '=';
        if (const auto* s = std::get_if<std::string>(&param.value))
            text += *s;
        else
            text += std::to_string(std::get<std::int64_t>(param.value));
    }
    if (!first) text += '}';
    return text;
}

namespace {
MenuEntry entry(const char* verb, const std::optional<StepName>& name, const NameResolver& resolve) {
    MenuEntry result;
    result.text = verb;
    if (!name) return result;
    result.enabled = true;
    if (resolve) {
        if (auto text = resolve(*name); text && !text->empty()) {
            result.text += ' ';
            result.text += *text;
        }
    }
    return result;
}
} // namespace

MenuEntry undo_entry(const std::optional<StepName>& name, const NameResolver& resolve) {
    return entry("Undo", name, resolve);
}
MenuEntry redo_entry(const std::optional<StepName>& name, const NameResolver& resolve) {
    return entry("Redo", name, resolve);
}

Selection restorable(const Selection& selection, const model::Score& score) {
    auto live = [&](Id id) { return id.is_valid() && score.find(id) != nullptr; };
    Selection result;
    switch (selection.kind) {
    case SelectionKind::none:
        return result;
    case SelectionKind::single:
    case SelectionKind::list:
        for (Id id : selection.ids)
            if (live(id)) result.ids.push_back(id);
        if (result.ids.empty()) return Selection{};
        result.kind = selection.kind == SelectionKind::single && result.ids.size() == 1
                          ? SelectionKind::single
                          : SelectionKind::list;
        return result;
    case SelectionKind::range:
        if (!live(selection.flow) || !live(selection.start.bar) || !live(selection.end.bar))
            return Selection{};
        for (Id staff : selection.staves)
            if (!live(staff)) return Selection{};
        return selection;
    }
    return result;
}

} // namespace jubelle::editing
