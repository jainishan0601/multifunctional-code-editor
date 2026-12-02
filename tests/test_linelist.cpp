#include <string>
#include <utility>
#include <vector>

#include "medit/LineList.hpp"
#include "test_framework.hpp"

using medit::LineList;
using medit::LineNode;

namespace {

// Walks the list forwards AND backwards so broken prev/next links are caught.
std::vector<std::string> contents(const LineList& list) {
    std::vector<std::string> forward;
    for (const LineNode* n = list.head(); n; n = n->next) forward.push_back(n->text);

    std::vector<std::string> backward;
    for (const LineNode* n = list.tail(); n; n = n->prev) backward.insert(backward.begin(), n->text);

    if (forward != backward || forward.size() != list.size()) {
        throw mtest::Failure{"LineList links are inconsistent"};
    }
    return forward;
}

using Lines = std::vector<std::string>;

}  // namespace

TEST(linelist_starts_empty) {
    LineList list;
    CHECK(list.empty());
    CHECK_EQ(list.size(), 0u);
    CHECK(list.head() == nullptr);
    CHECK(list.tail() == nullptr);
    CHECK(list.node(0) == nullptr);
}

TEST(linelist_insert_all_four_cases) {
    LineList list;
    CHECK(list.insert(0, "b"));   // empty
    CHECK(list.insert(0, "a"));   // head
    CHECK(list.insert(2, "d"));   // tail
    CHECK(list.insert(2, "c"));   // middle
    CHECK(contents(list) == (Lines{"a", "b", "c", "d"}));
    CHECK(list.head()->prev == nullptr);
    CHECK(list.tail()->next == nullptr);
}

TEST(linelist_rejects_out_of_range) {
    LineList list;
    CHECK(!list.insert(1, "x"));
    list.pushBack("a");
    CHECK(!list.insert(5, "x"));
    CHECK(!list.erase(1));
    CHECK(contents(list) == (Lines{"a"}));
}

TEST(linelist_node_lookup_from_both_ends) {
    LineList list;
    for (int i = 0; i < 9; ++i) list.pushBack(std::string(1, static_cast<char>('a' + i)));
    for (std::size_t i = 0; i < 9; ++i) {
        CHECK(list.node(i) != nullptr);
        CHECK_EQ(list.node(i)->text, std::string(1, static_cast<char>('a' + i)));
    }
    CHECK(list.node(9) == nullptr);
}

TEST(linelist_erase_head_middle_tail_only) {
    LineList list;
    for (const char* s : {"a", "b", "c", "d"}) list.pushBack(s);

    std::string removed;
    CHECK(list.erase(0, &removed));
    CHECK_EQ(removed, std::string("a"));
    CHECK(contents(list) == (Lines{"b", "c", "d"}));

    CHECK(list.erase(1, &removed));
    CHECK_EQ(removed, std::string("c"));
    CHECK(contents(list) == (Lines{"b", "d"}));

    CHECK(list.erase(1, &removed));
    CHECK_EQ(removed, std::string("d"));
    CHECK(contents(list) == (Lines{"b"}));

    CHECK(list.erase(0, &removed));  // single node is both head and tail
    CHECK(list.empty());
    CHECK(list.head() == nullptr);
    CHECK(list.tail() == nullptr);
}

TEST(linelist_move_transfers_ownership) {
    LineList a;
    a.pushBack("x");
    a.pushBack("y");

    LineList b(std::move(a));
    CHECK(a.empty());
    CHECK(contents(b) == (Lines{"x", "y"}));

    LineList c;
    c.pushBack("old");
    c = std::move(b);
    CHECK(b.empty());
    CHECK(contents(c) == (Lines{"x", "y"}));
}

TEST(linelist_clear_then_reuse) {
    LineList list;
    for (int i = 0; i < 100; ++i) list.pushBack("line");
    list.clear();
    CHECK(list.empty());
    list.pushBack("again");
    CHECK(contents(list) == (Lines{"again"}));
}
