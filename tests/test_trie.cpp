#include <string>
#include <vector>

#include "medit/Trie.hpp"
#include "test_framework.hpp"

using medit::Trie;
using Words = std::vector<std::string>;

TEST(trie_insert_and_contains) {
    Trie t;
    CHECK(t.insert("int"));
    CHECK(t.insert("if"));
    CHECK(t.contains("int"));
    CHECK(t.contains("if"));
    CHECK(!t.contains("i"));      // prefix only
    CHECK(!t.contains("in"));     // prefix only
    CHECK(!t.contains("into"));   // longer than any key
    CHECK(!t.contains(""));
    CHECK_EQ(t.size(), 2u);
}

TEST(trie_shares_prefixes) {
    Trie t;
    t.insert("int");
    t.insert("if");
    // root + i + n + t + f: two keywords, five nodes instead of seven.
    CHECK_EQ(t.nodeCount(), 5u);
}

TEST(trie_rejects_duplicates_and_empty) {
    Trie t;
    CHECK(t.insert("for"));
    CHECK(!t.insert("for"));
    CHECK(!t.insert(""));
    CHECK_EQ(t.size(), 1u);
}

TEST(trie_has_prefix) {
    Trie t;
    t.insert("namespace");
    CHECK(t.hasPrefix(""));
    CHECK(t.hasPrefix("name"));
    CHECK(t.hasPrefix("namespace"));
    CHECK(!t.hasPrefix("names!"));
}

TEST(trie_with_prefix_sorted_and_limited) {
    Trie t;
    for (const char* w : {"const", "constexpr", "continue", "class", "char", "co_await"}) t.insert(w);
    CHECK(t.withPrefix("con") == (Words{"const", "constexpr", "continue"}));
    CHECK(t.withPrefix("con", 2) == (Words{"const", "constexpr"}));
    CHECK(t.withPrefix("c").size() == 6u);
    CHECK(t.withPrefix("x").empty());
    CHECK(t.withPrefix("con", 0).empty());
}

TEST(trie_remove_prunes_unused_nodes) {
    Trie t;
    t.insert("int");
    t.insert("if");
    CHECK(t.remove("int"));
    CHECK(!t.contains("int"));
    CHECK(t.contains("if"));
    CHECK_EQ(t.nodeCount(), 3u);  // root + i + f
    CHECK(!t.remove("int"));
    CHECK(!t.remove("i"));        // a prefix, not a stored word
}

TEST(trie_remove_keeps_longer_words) {
    Trie t;
    t.insert("do");
    t.insert("double");
    CHECK(t.remove("do"));
    CHECK(!t.contains("do"));
    CHECK(t.contains("double"));
    CHECK(t.hasPrefix("do"));
}

TEST(trie_handles_non_alpha_bytes) {
    Trie t;
    CHECK(t.insert("co_await"));
    CHECK(t.insert("char8_t"));
    CHECK(t.insert("\xC3\xA9t\xC3\xA9"));  // UTF-8 bytes
    CHECK(t.contains("char8_t"));
    CHECK(t.contains("\xC3\xA9t\xC3\xA9"));
}
