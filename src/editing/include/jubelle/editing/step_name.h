// jubelle_editing: history step names (SPEC-020 section 5.3).
//
// A name is a message key plus parameters (SPEC-020-R-15), never finished
// text, so that it is shown in the interface language of the moment and can
// be listed in diagnostics without score content. Parameters that carry user
// content (typed text, titles, lyrics) are marked and are left out of every
// diagnostic form (SPEC-020-R-16). There is no parameter type for object
// identities, so a name cannot hold one (SPEC-020-R-16, SPEC-001-R-158).
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace jubelle::editing {

struct NameParam {
    std::string name;
    std::variant<std::string, std::int64_t> value;
    bool content = false; // user content: never in diagnostics or logs
    friend bool operator==(const NameParam&, const NameParam&) = default;
};

struct StepName {
    std::string key; // e.g. "add-articulation"
    std::vector<NameParam> params;

    bool empty() const noexcept { return key.empty(); }
    friend bool operator==(const StepName&, const StepName&) = default;
};

// "key{a=1, b=x}" with every content parameter omitted (SPEC-020-R-15, R-16):
// the form used in diagnostics and Report a Bug.
std::string diagnostic_form(const StepName& name);

// Resolves a name to text in the current interface language. Returns
// nullopt for an unknown key. The catalogue itself belongs to the interface
// layer; tests supply their own.
using NameResolver = std::function<std::optional<std::string>(const StepName&)>;

// The Edit menu entries (SPEC-020-R-14): "Undo <name>" / "Redo <name>" when
// available, greyed "Undo" / "Redo" otherwise. An unknown key falls back to
// the bare verb rather than showing the key (no technical text on screen).
struct MenuEntry {
    bool enabled = false;
    std::string text;
};
MenuEntry undo_entry(const std::optional<StepName>& name, const NameResolver& resolve);
MenuEntry redo_entry(const std::optional<StepName>& name, const NameResolver& resolve);

} // namespace jubelle::editing
