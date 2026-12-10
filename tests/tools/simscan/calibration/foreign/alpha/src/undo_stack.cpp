// Pseudo-foreign calibration code (invented for the scanner's self-test).
// An undo stack of reversible commands with merging, macro groups and a clean
// marker.

#include "alpha/undo_stack.h"

#include <cassert>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace alpha {

Command::~Command() = default;

bool Command::mergeWith(const Command&)
{
    return false;
}

MacroCommand::MacroCommand(std::string label) : label_(std::move(label)) {}

void MacroCommand::add(std::unique_ptr<Command> c)
{
    children_.push_back(std::move(c));
}

void MacroCommand::redo()
{
    for (auto& c : children_) {
        c->redo();
    }
}

void MacroCommand::undo()
{
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        (*it)->undo();
    }
}

std::string MacroCommand::label() const
{
    return label_;
}

void UndoStack::push(std::unique_ptr<Command> c)
{
    assert(c);
    c->redo();
    if (!open_.empty()) {
        open_.back()->add(std::move(c));
        return;
    }
    // A new command after some undos discards the redo branch; if the clean
    // state was on that branch, the stack can no longer return to clean.
    if (index_ < commands_.size()) {
        if (cleanIndex_ > static_cast<long>(index_)) {
            cleanIndex_ = -1;
        }
        commands_.erase(commands_.begin() + static_cast<std::ptrdiff_t>(index_), commands_.end());
    }
    if (index_ > 0 && mergeAllowed_ && static_cast<long>(index_) != cleanIndex_) {
        Command& last = *commands_[index_ - 1];
        if (last.id() >= 0 && last.id() == c->id() && last.mergeWith(*c)) {
            notify();
            return;
        }
    }
    commands_.push_back(std::move(c));
    ++index_;
    trimToLimit();
    notify();
}

void UndoStack::beginMacro(const std::string& label)
{
    open_.push_back(std::make_unique<MacroCommand>(label));
}

void UndoStack::endMacro()
{
    assert(!open_.empty());
    std::unique_ptr<MacroCommand> m = std::move(open_.back());
    open_.pop_back();
    if (m->empty()) {
        return;
    }
    if (!open_.empty()) {
        open_.back()->add(std::move(m));
        return;
    }
    if (index_ < commands_.size()) {
        commands_.erase(commands_.begin() + static_cast<std::ptrdiff_t>(index_), commands_.end());
    }
    commands_.push_back(std::move(m));
    ++index_;
    trimToLimit();
    notify();
}

bool UndoStack::canUndo() const
{
    return open_.empty() && index_ > 0;
}

bool UndoStack::canRedo() const
{
    return open_.empty() && index_ < commands_.size();
}

void UndoStack::undo()
{
    if (!canUndo()) {
        return;
    }
    --index_;
    commands_[index_]->undo();
    notify();
}

void UndoStack::redo()
{
    if (!canRedo()) {
        return;
    }
    commands_[index_]->redo();
    ++index_;
    notify();
}

void UndoStack::setClean()
{
    cleanIndex_ = static_cast<long>(index_);
    notify();
}

bool UndoStack::isClean() const
{
    return cleanIndex_ == static_cast<long>(index_);
}

std::string UndoStack::undoText() const
{
    return canUndo() ? commands_[index_ - 1]->label() : std::string();
}

std::string UndoStack::redoText() const
{
    return canRedo() ? commands_[index_]->label() : std::string();
}

void UndoStack::setLimit(std::size_t limit)
{
    limit_ = limit;
    trimToLimit();
}

void UndoStack::trimToLimit()
{
    if (limit_ == 0) {
        return;
    }
    while (commands_.size() > limit_ && index_ > 0) {
        commands_.erase(commands_.begin());
        --index_;
        if (cleanIndex_ >= 0) {
            --cleanIndex_;
        }
    }
}

void UndoStack::clear()
{
    commands_.clear();
    open_.clear();
    index_ = 0;
    cleanIndex_ = 0;
    notify();
}

void UndoStack::onChanged(std::function<void()> fn)
{
    listeners_.push_back(std::move(fn));
}

void UndoStack::notify()
{
    for (auto& fn : listeners_) {
        fn();
    }
}

// A command that sets one value and remembers the old one; consecutive edits
// of the same property merge into a single undo step.
template <typename T>
class SetValueCommand : public Command {
public:
    SetValueCommand(T* target, T value, int mergeId)
        : target_(target), before_(*target), after_(std::move(value)), mergeId_(mergeId)
    {
    }

    void redo() override { *target_ = after_; }
    void undo() override { *target_ = before_; }
    int id() const override { return mergeId_; }
    std::string label() const override { return "Change value"; }

    bool mergeWith(const Command& other) override
    {
        auto* o = dynamic_cast<const SetValueCommand*>(&other);
        if (!o || o->target_ != target_) {
            return false;
        }
        after_ = o->after_;
        return true;
    }

private:
    T* target_;
    T before_;
    T after_;
    int mergeId_;
};

std::unique_ptr<Command> makeSetDouble(double* target, double value, int mergeId)
{
    return std::make_unique<SetValueCommand<double>>(target, value, mergeId);
}

std::unique_ptr<Command> makeSetInt(int* target, int value, int mergeId)
{
    return std::make_unique<SetValueCommand<int>>(target, value, mergeId);
}

std::unique_ptr<Command> makeSetText(std::string* target, std::string value, int mergeId)
{
    return std::make_unique<SetValueCommand<std::string>>(target, std::move(value), mergeId);
}

} // namespace alpha
