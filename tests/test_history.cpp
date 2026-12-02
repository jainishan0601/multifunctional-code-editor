#include <string>

#include "medit/History.hpp"
#include "test_framework.hpp"

using medit::ActionType;
using medit::BoundedStack;
using medit::Command;
using medit::History;
using medit::Transaction;

namespace {

Transaction tx(const std::string& label) {
    return Transaction{label, {Command{ActionType::Insert, 0, "", label}}};
}

}  // namespace

TEST(bounded_stack_is_lifo) {
    BoundedStack<int> s(10);
    s.push(1);
    s.push(2);
    s.push(3);
    CHECK_EQ(s.top(), 3);
    CHECK_EQ(s.fromTop(2), 1);
    CHECK_EQ(s.pop(), 3);
    CHECK_EQ(s.pop(), 2);
    CHECK_EQ(s.size(), 1u);
}

TEST(bounded_stack_evicts_oldest) {
    BoundedStack<int> s(3);
    CHECK(!s.push(1));
    CHECK(!s.push(2));
    CHECK(!s.push(3));
    CHECK(s.push(4));  // 1 is evicted
    CHECK_EQ(s.size(), 3u);
    CHECK_EQ(s.pop(), 4);
    CHECK_EQ(s.pop(), 3);
    CHECK_EQ(s.pop(), 2);
    CHECK(s.empty());
}

TEST(bounded_stack_shrinking_capacity_trims_bottom) {
    BoundedStack<int> s(5);
    for (int i = 1; i <= 5; ++i) s.push(i);
    s.setCapacity(2);
    CHECK_EQ(s.size(), 2u);
    CHECK_EQ(s.pop(), 5);
    CHECK_EQ(s.pop(), 4);
}

TEST(history_record_clears_redo) {
    History h;
    h.record(tx("a"));
    h.record(tx("b"));
    h.pushRedo(h.popUndo());
    CHECK(h.canRedo());
    h.record(tx("c"));  // a new action discards the redo branch
    CHECK(!h.canRedo());
    CHECK_EQ(h.undoStack().top().label, std::string("c"));
}

TEST(history_push_undo_keeps_redo) {
    History h;
    h.record(tx("a"));
    h.record(tx("b"));
    h.pushRedo(h.popUndo());
    h.pushRedo(h.popUndo());
    h.pushUndo(h.popRedo());  // redo of "a" must leave "b" redoable
    CHECK(h.canRedo());
    CHECK_EQ(h.redoStack().top().label, std::string("b"));
}

TEST(history_is_bounded) {
    History h(3);
    for (int i = 0; i < 10; ++i) h.record(tx("t"));
    CHECK_EQ(h.undoStack().size(), 3u);
    CHECK_EQ(h.capacity(), 3u);
}

TEST(action_type_names) {
    CHECK_EQ(std::string(medit::toString(ActionType::Insert)), std::string("insert"));
    CHECK_EQ(std::string(medit::toString(ActionType::Delete)), std::string("delete"));
    CHECK_EQ(std::string(medit::toString(ActionType::Replace)), std::string("replace"));
}
