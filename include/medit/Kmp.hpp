// Knuth–Morris–Pratt pattern matching, the engine behind find / replace.
//
// The LPS ("longest proper prefix that is also a suffix") table is built once
// per pattern in O(m). Scanning a text of length n is then O(n): the text cursor
// never moves backwards, only the pattern cursor falls back through the table.
//
// KmpMatcher keeps the table so one pattern can be run over every line of a
// document without rebuilding it.
#pragma once

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace medit {

class KmpMatcher {
public:
    static constexpr std::size_t npos = std::string::npos;
    static constexpr std::size_t unlimited = std::numeric_limits<std::size_t>::max();

    explicit KmpMatcher(std::string pattern);

    const std::string& pattern() const noexcept { return pattern_; }
    const std::vector<std::size_t>& lps() const noexcept { return lps_; }

    // Index of the first match at or after `from`, or npos. An empty pattern never matches.
    std::size_t findFirst(const std::string& text, std::size_t from = 0) const;

    // Start index of every match. Non-overlapping by default ("aaaa"/"aa" -> 0, 2);
    // with `overlapping` every occurrence is reported ("aaaa"/"aa" -> 0, 1, 2).
    std::vector<std::size_t> findAll(const std::string& text, bool overlapping = false) const;

    // Replaces up to `maxReplacements` non-overlapping matches, left to right.
    // The number actually replaced is written to `replaced` when provided.
    std::string replace(const std::string& text, const std::string& replacement,
                        std::size_t maxReplacements = unlimited,
                        std::size_t* replaced = nullptr) const;

private:
    std::vector<std::size_t> scan(const std::string& text, std::size_t from,
                                  std::size_t maxMatches, bool overlapping) const;

    std::string pattern_;
    std::vector<std::size_t> lps_;
};

namespace kmp {

// lps[i] = length of the longest proper prefix of pattern[0..i] that is also a suffix.
std::vector<std::size_t> buildLps(const std::string& pattern);

std::size_t find(const std::string& text, const std::string& pattern, std::size_t from = 0);
std::vector<std::size_t> findAll(const std::string& text, const std::string& pattern,
                                 bool overlapping = false);
std::string replaceFirst(const std::string& text, const std::string& from, const std::string& to);
std::string replaceAll(const std::string& text, const std::string& from, const std::string& to,
                       std::size_t* replaced = nullptr);

}  // namespace kmp
}  // namespace medit
