// Real-time syntax highlighting for C/C++-like source.
//
// A line is split into tokens without discarding anything: concatenating the
// token texts always reproduces the original line byte-for-byte, so indentation
// and punctuation order are preserved. Each identifier is classified with an
// O(L) trie lookup against the keyword set.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "medit/Trie.hpp"

namespace medit {

enum class TokenKind {
    Keyword,
    Identifier,
    Number,
    String,
    Comment,
    Preprocessor,
    Whitespace,
    Punctuation
};

const char* toString(TokenKind kind) noexcept;

struct Token {
    TokenKind kind;
    std::string text;
};

class SyntaxHighlighter {
public:
    // Loads the default C++ keyword set.
    SyntaxHighlighter();

    bool addKeyword(const std::string& word) { return keywords_.insert(word); }
    bool removeKeyword(const std::string& word) { return keywords_.remove(word); }
    bool isKeyword(const std::string& word) const { return keywords_.contains(word); }
    const Trie& keywords() const noexcept { return keywords_; }

    std::vector<Token> tokenize(const std::string& line) const;

    // Returns the line wrapped in ANSI colour codes, or unchanged when !color.
    std::string highlight(const std::string& line, bool color = true) const;

    static const std::vector<std::string>& defaultKeywords();

private:
    Trie keywords_;
};

}  // namespace medit
