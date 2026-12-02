// Undo / redo history built on two stacks of Command objects (Command pattern).
//
// Every edit is described by a Command that stores both the state before and
// after the change, so the same object can be undone and redone. Commands are
// grouped into Transactions so a multi-line operation (e.g. replace-all across the
// document) is undone in a single step.
//
// The stacks are bounded: once `capacity` transactions are stored the oldest is
// discarded, so memory does not grow forever in a long editing session.
#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace medit {

enum class ActionType { Insert, Delete, Replace };

const char* toString(ActionType type) noexcept;

struct Command {
    ActionType type;
    std::size_t line;    // 0-based line the action applies to
    std::string before;  // text before the action (Delete, Replace)
    std::string after;   // text after the action (Insert, Replace)
};

struct Transaction {
    std::string label;              // human readable, e.g. "insert line 3"
    std::vector<Command> commands;  // applied in order; undone in reverse order
};

// A LIFO stack with a maximum size. Pushing onto a full stack evicts the bottom.
template <typename T>
class BoundedStack {
public:
    explicit BoundedStack(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}

    // Returns true if the oldest element had to be evicted.
    bool push(T value) {
        items_.push_back(std::move(value));
        if (items_.size() > capacity_) {
            items_.pop_front();
            return true;
        }
        return false;
    }

    // Precondition: !empty().
    T pop() {
        T value = std::move(items_.back());
        items_.pop_back();
        return value;
    }

    const T& top() const { return items_.back(); }

    // i = 0 is the top of the stack (most recent).
    const T& fromTop(std::size_t i) const { return items_[items_.size() - 1 - i]; }

    bool empty() const noexcept { return items_.empty(); }
    std::size_t size() const noexcept { return items_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    void clear() noexcept { items_.clear(); }

    void setCapacity(std::size_t capacity) {
        capacity_ = capacity == 0 ? 1 : capacity;
        while (items_.size() > capacity_) items_.pop_front();
    }

private:
    std::deque<T> items_;
    std::size_t capacity_;
};

class History {
public:
    static constexpr std::size_t kDefaultCapacity = 1000;

    explicit History(std::size_t capacity = kDefaultCapacity) : undo_(capacity), redo_(capacity) {}

    // A brand-new user action: push onto undo and invalidate the redo branch.
    void record(Transaction t) {
        undo_.push(std::move(t));
        redo_.clear();
    }

    bool canUndo() const noexcept { return !undo_.empty(); }
    bool canRedo() const noexcept { return !redo_.empty(); }

    // Move transactions between the two stacks. Precondition for pop*: can*().
    Transaction popUndo() { return undo_.pop(); }
    Transaction popRedo() { return redo_.pop(); }
    void pushUndo(Transaction t) { undo_.push(std::move(t)); }  // redo -> undo, keeps redo stack
    void pushRedo(Transaction t) { redo_.push(std::move(t)); }

    const BoundedStack<Transaction>& undoStack() const noexcept { return undo_; }
    const BoundedStack<Transaction>& redoStack() const noexcept { return redo_; }

    std::size_t capacity() const noexcept { return undo_.capacity(); }
    void setCapacity(std::size_t capacity) {
        undo_.setCapacity(capacity);
        redo_.setCapacity(capacity);
    }

    void clear() noexcept {
        undo_.clear();
        redo_.clear();
    }

private:
    BoundedStack<Transaction> undo_;
    BoundedStack<Transaction> redo_;
};

}  // namespace medit
