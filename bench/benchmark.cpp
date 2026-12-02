// Micro-benchmarks that show *why* each data structure was chosen.
//
//   1. KMP vs naive matching on an adversarial input (naive is O(n*m)).
//   2. Trie keyword lookup vs a linear scan over the keyword list.
//   3. Mid-document line insertion: linked list splice vs std::vector shift.
//
// Build in Release mode for meaningful numbers.

#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "medit/Kmp.hpp"
#include "medit/LineList.hpp"
#include "medit/SyntaxHighlighter.hpp"

namespace {

using Clock = std::chrono::steady_clock;

template <typename F>
double millis(F&& f) {
    const auto start = Clock::now();
    f();
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::size_t naiveFindFirst(const std::string& text, const std::string& pat) {
    const std::size_t n = text.size(), m = pat.size();
    for (std::size_t i = 0; i + m <= n; ++i) {
        std::size_t j = 0;
        while (j < m && text[i + j] == pat[j]) ++j;
        if (j == m) return i;
    }
    return std::string::npos;
}

void report(const char* name, double a, const char* aName, double b, const char* bName) {
    std::cout << std::left << std::setw(34) << name << std::right << std::fixed << std::setprecision(2)
              << std::setw(10) << a << " ms (" << aName << ")   " << std::setw(10) << b << " ms ("
              << bName << ")   speed-up x" << std::setprecision(1) << (b > 0 ? a / b : 0.0) << '\n';
}

}  // namespace

int main() {
    volatile std::size_t sink = 0;  // keeps the optimiser honest

    // 1. Adversarial matching: text "aaaa...a", pattern "aaa...ab".
    {
        const std::string text(2000000, 'a');
        const std::string pat = std::string(2000, 'a') + "b";
        const double naive = millis([&] { sink = sink + naiveFindFirst(text, pat); });
        const double kmp = millis([&] { sink = sink + medit::kmp::find(text, pat); });
        report("search (2M text, 2001 pattern)", naive, "naive", kmp, "KMP");
    }

    // 2. Keyword lookup for 2M identifier tokens.
    {
        medit::SyntaxHighlighter h;
        const std::vector<std::string>& list = medit::SyntaxHighlighter::defaultKeywords();
        const std::vector<std::string> tokens = {"int", "value", "return", "counter", "while",
                                                 "index", "static_cast", "result", "x", "volatile"};
        const std::size_t rounds = 200000;

        const double linear = millis([&] {
            for (std::size_t r = 0; r < rounds; ++r)
                for (const std::string& t : tokens)
                    for (const std::string& k : list)
                        if (k == t) { sink = sink + 1; break; }
        });
        const double trie = millis([&] {
            for (std::size_t r = 0; r < rounds; ++r)
                for (const std::string& t : tokens) sink = sink + (h.isKeyword(t) ? 1u : 0u);
        });
        report("keyword lookup (2M tokens)", linear, "linear", trie, "trie");
    }

    // 3. 20k inserts, each just after the first line of a growing document.
    //    The vector shifts every later line; the list only rewires four pointers.
    {
        const std::size_t inserts = 20000;
        const double vec = millis([&] {
            std::vector<std::string> v(1, "first");
            for (std::size_t i = 0; i < inserts; ++i) v.insert(v.begin() + 1, "    some line of code;");
            sink = sink + v.size();
        });
        const double list = millis([&] {
            medit::LineList l;
            l.pushBack("first");
            for (std::size_t i = 0; i < inserts; ++i) l.insert(1, "    some line of code;");
            sink = sink + l.size();
        });
        report("insert near top (20k lines)", vec, "vector", list, "linked list");
    }

    return sink == 42 ? 1 : 0;
}
