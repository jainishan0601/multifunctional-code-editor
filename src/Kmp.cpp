#include "medit/Kmp.hpp"

#include <utility>

namespace medit {

constexpr std::size_t KmpMatcher::npos;
constexpr std::size_t KmpMatcher::unlimited;

namespace kmp {

std::vector<std::size_t> buildLps(const std::string& pattern) {
    const std::size_t m = pattern.size();
    std::vector<std::size_t> lps(m, 0);

    std::size_t len = 0;  // length of the current border
    std::size_t i = 1;    // lps[0] is always 0
    while (i < m) {
        if (pattern[i] == pattern[len]) {
            lps[i++] = ++len;           // extend the border
        } else if (len != 0) {
            len = lps[len - 1];         // fall back to the next shorter border; retry same i
        } else {
            lps[i++] = 0;               // no border here
        }
    }
    return lps;
}

}  // namespace kmp

KmpMatcher::KmpMatcher(std::string pattern)
    : pattern_(std::move(pattern)), lps_(kmp::buildLps(pattern_)) {}

std::vector<std::size_t> KmpMatcher::scan(const std::string& text, std::size_t from,
                                          std::size_t maxMatches, bool overlapping) const {
    std::vector<std::size_t> hits;
    const std::size_t n = text.size();
    const std::size_t m = pattern_.size();
    if (m == 0 || maxMatches == 0 || from >= n || m > n - from) return hits;

    std::size_t j = 0;  // characters of the pattern currently matched
    for (std::size_t i = from; i < n; ++i) {
        while (j > 0 && text[i] != pattern_[j]) j = lps_[j - 1];
        if (text[i] == pattern_[j]) ++j;
        if (j == m) {
            hits.push_back(i + 1 - m);
            if (hits.size() == maxMatches) break;
            // Overlapping: keep the matched border. Non-overlapping: start afresh.
            j = overlapping ? lps_[m - 1] : 0;
        }
    }
    return hits;
}

std::size_t KmpMatcher::findFirst(const std::string& text, std::size_t from) const {
    const std::vector<std::size_t> hits = scan(text, from, 1, false);
    return hits.empty() ? npos : hits.front();
}

std::vector<std::size_t> KmpMatcher::findAll(const std::string& text, bool overlapping) const {
    return scan(text, 0, unlimited, overlapping);
}

std::string KmpMatcher::replace(const std::string& text, const std::string& replacement,
                                std::size_t maxReplacements, std::size_t* replaced) const {
    const std::vector<std::size_t> hits = scan(text, 0, maxReplacements, false);
    if (replaced) *replaced = hits.size();
    if (hits.empty()) return text;

    std::string out;
    out.reserve(text.size() + hits.size() * replacement.size());
    std::size_t last = 0;
    for (std::size_t pos : hits) {
        out.append(text, last, pos - last);
        out += replacement;
        last = pos + pattern_.size();
    }
    out.append(text, last, std::string::npos);
    return out;
}

namespace kmp {

std::size_t find(const std::string& text, const std::string& pattern, std::size_t from) {
    return KmpMatcher(pattern).findFirst(text, from);
}

std::vector<std::size_t> findAll(const std::string& text, const std::string& pattern,
                                 bool overlapping) {
    return KmpMatcher(pattern).findAll(text, overlapping);
}

std::string replaceFirst(const std::string& text, const std::string& from, const std::string& to) {
    return KmpMatcher(from).replace(text, to, 1);
}

std::string replaceAll(const std::string& text, const std::string& from, const std::string& to,
                       std::size_t* replaced) {
    return KmpMatcher(from).replace(text, to, KmpMatcher::unlimited, replaced);
}

}  // namespace kmp
}  // namespace medit
