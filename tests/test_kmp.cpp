#include <random>
#include <string>
#include <vector>

#include "medit/Kmp.hpp"
#include "test_framework.hpp"

using medit::KmpMatcher;
using Positions = std::vector<std::size_t>;

namespace {

// Reference implementation built on std::string::find.
Positions naiveFindAll(const std::string& text, const std::string& pat, bool overlapping) {
    Positions out;
    if (pat.empty()) return out;
    std::size_t pos = text.find(pat);
    while (pos != std::string::npos) {
        out.push_back(pos);
        pos = text.find(pat, pos + (overlapping ? 1 : pat.size()));
    }
    return out;
}

std::string randomString(std::mt19937& rng, std::size_t maxLen, const std::string& alphabet) {
    std::uniform_int_distribution<std::size_t> len(0, maxLen);
    std::uniform_int_distribution<std::size_t> pick(0, alphabet.size() - 1);
    std::string s(len(rng), ' ');
    for (char& c : s) c = alphabet[pick(rng)];
    return s;
}

}  // namespace

TEST(kmp_lps_textbook_examples) {
    CHECK(medit::kmp::buildLps("ababa") == (Positions{0, 0, 1, 2, 3}));
    CHECK(medit::kmp::buildLps("aabaaab") == (Positions{0, 1, 0, 1, 2, 2, 3}));
    CHECK(medit::kmp::buildLps("abcd") == (Positions{0, 0, 0, 0}));
    CHECK(medit::kmp::buildLps("aaaa") == (Positions{0, 1, 2, 3}));
    CHECK(medit::kmp::buildLps("").empty());
}

TEST(kmp_find_first) {
    CHECK_EQ(medit::kmp::find("hello world", "world"), 6u);
    CHECK_EQ(medit::kmp::find("hello world", "o"), 4u);
    CHECK_EQ(medit::kmp::find("hello world", "o", 5), 7u);
    CHECK(medit::kmp::find("hello", "xyz") == KmpMatcher::npos);
    CHECK(medit::kmp::find("hello", "") == KmpMatcher::npos);
    CHECK(medit::kmp::find("", "a") == KmpMatcher::npos);
    CHECK(medit::kmp::find("ab", "abc") == KmpMatcher::npos);
    CHECK(medit::kmp::find("abc", "c", 10) == KmpMatcher::npos);
}

TEST(kmp_find_all_overlap_modes) {
    CHECK(medit::kmp::findAll("aaaa", "aa") == (Positions{0, 2}));
    CHECK(medit::kmp::findAll("aaaa", "aa", true) == (Positions{0, 1, 2}));
    CHECK(medit::kmp::findAll("abababa", "aba", true) == (Positions{0, 2, 4}));
    CHECK(medit::kmp::findAll("abababa", "aba") == (Positions{0, 4}));
}

TEST(kmp_replace_first_matches_design_trace) {
    // The trace from the design notes: only the 'x' at index 8 is replaced.
    CHECK_EQ(medit::kmp::replaceFirst("    int x = 10;", "x", "count"),
             std::string("    int count = 10;"));
    CHECK_EQ(medit::kmp::replaceFirst("no match here", "zzz", "y"), std::string("no match here"));
    CHECK_EQ(medit::kmp::replaceFirst("abc", "", "y"), std::string("abc"));
}

TEST(kmp_replace_all_counts) {
    std::size_t n = 0;
    CHECK_EQ(medit::kmp::replaceAll("x + x * x", "x", "y", &n), std::string("y + y * y"));
    CHECK_EQ(n, 3u);
    CHECK_EQ(medit::kmp::replaceAll("aaaa", "aa", "b", &n), std::string("bb"));
    CHECK_EQ(n, 2u);
    CHECK_EQ(medit::kmp::replaceAll("abc", "abc", "", &n), std::string(""));
    CHECK_EQ(n, 1u);
    // Replacement containing the pattern must not loop forever.
    CHECK_EQ(medit::kmp::replaceAll("a.a", "a", "aa", &n), std::string("aa.aa"));
    CHECK_EQ(n, 2u);
}

TEST(kmp_matcher_reusable_across_texts) {
    const KmpMatcher m("needle");
    CHECK_EQ(m.findFirst("haystack with needle"), 14u);
    CHECK(m.findAll("needle needle").size() == 2u);
    CHECK(m.findFirst("nothing") == KmpMatcher::npos);
    std::size_t n = 0;
    CHECK_EQ(m.replace("needle needle needle", "pin", 2, &n), std::string("pin pin needle"));
    CHECK_EQ(n, 2u);
}

TEST(kmp_randomized_against_std_find) {
    std::mt19937 rng(12345);
    for (int iter = 0; iter < 3000; ++iter) {
        const std::string text = randomString(rng, 60, "ab");
        std::string pat = randomString(rng, 6, "ab");
        if (pat.empty()) pat = "a";
        CHECK(medit::kmp::findAll(text, pat, false) == naiveFindAll(text, pat, false));
        CHECK(medit::kmp::findAll(text, pat, true) == naiveFindAll(text, pat, true));
    }
}
