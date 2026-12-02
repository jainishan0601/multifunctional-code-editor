#include "medit/SyntaxHighlighter.hpp"

#include <cctype>

namespace medit {

namespace {

// <cctype> functions are undefined for negative values, which a plain `char`
// holding a non-ASCII byte can be. Always go through unsigned char.
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }
bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isBlank(char c) { return c == ' ' || c == '\t'; }
bool isIdentStart(char c) { return isAlpha(c) || c == '_'; }
bool isIdentChar(char c) { return isAlnum(c) || c == '_'; }

const char* colorFor(TokenKind kind) {
    switch (kind) {
        case TokenKind::Keyword:      return "\033[1;34m";  // bold blue
        case TokenKind::Number:       return "\033[35m";    // magenta
        case TokenKind::String:       return "\033[32m";    // green
        case TokenKind::Comment:      return "\033[90m";    // grey
        case TokenKind::Preprocessor: return "\033[36m";    // cyan
        default:                      return nullptr;       // printed as-is
    }
}

const char* const kReset = "\033[0m";

}  // namespace

const char* toString(TokenKind kind) noexcept {
    switch (kind) {
        case TokenKind::Keyword:      return "keyword";
        case TokenKind::Identifier:   return "identifier";
        case TokenKind::Number:       return "number";
        case TokenKind::String:       return "string";
        case TokenKind::Comment:      return "comment";
        case TokenKind::Preprocessor: return "preprocessor";
        case TokenKind::Whitespace:   return "whitespace";
        case TokenKind::Punctuation:  return "punctuation";
    }
    return "unknown";
}

const std::vector<std::string>& SyntaxHighlighter::defaultKeywords() {
    static const std::vector<std::string> keywords = {
        "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch",
        "char", "char8_t", "char16_t", "char32_t", "class", "concept", "const",
        "consteval", "constexpr", "constinit", "const_cast", "continue", "co_await",
        "co_return", "co_yield", "decltype", "default", "delete", "do", "double",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false",
        "final", "float", "for", "friend", "goto", "if", "inline", "int", "long",
        "mutable", "namespace", "new", "noexcept", "not", "nullptr", "operator", "or",
        "override", "private", "protected", "public", "register", "reinterpret_cast",
        "requires", "return", "short", "signed", "sizeof", "static", "static_assert",
        "static_cast", "struct", "switch", "template", "this", "thread_local", "throw",
        "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using",
        "virtual", "void", "volatile", "wchar_t", "while"};
    return keywords;
}

SyntaxHighlighter::SyntaxHighlighter() {
    for (const std::string& kw : defaultKeywords()) keywords_.insert(kw);
}

std::vector<Token> SyntaxHighlighter::tokenize(const std::string& s) const {
    std::vector<Token> out;
    const std::size_t n = s.size();
    const std::size_t firstNonBlank = s.find_first_not_of(" \t");

    std::size_t i = 0;
    while (i < n) {
        const char c = s[i];
        std::size_t j = i + 1;
        TokenKind kind = TokenKind::Punctuation;

        if (isBlank(c)) {
            while (j < n && isBlank(s[j])) ++j;
            kind = TokenKind::Whitespace;
        } else if (c == '/' && i + 1 < n && s[i + 1] == '/') {
            j = n;  // line comment runs to end of line
            kind = TokenKind::Comment;
        } else if (c == '/' && i + 1 < n && s[i + 1] == '*') {
            const std::size_t close = s.find("*/", i + 2);
            j = close == std::string::npos ? n : close + 2;
            kind = TokenKind::Comment;
        } else if (c == '"' || c == '\'') {
            while (j < n && s[j] != c) j += (s[j] == '\\' && j + 1 < n) ? 2 : 1;
            if (j < n) ++j;  // include the closing quote
            kind = TokenKind::String;
        } else if (c == '#' && i == firstNonBlank) {
            while (j < n && isBlank(s[j])) ++j;        // "#  include" is legal
            while (j < n && isIdentChar(s[j])) ++j;
            kind = TokenKind::Preprocessor;
        } else if (isDigit(c) || (c == '.' && i + 1 < n && isDigit(s[i + 1]))) {
            while (j < n && (isAlnum(s[j]) || s[j] == '.')) ++j;  // 42, 3.14, 0xFF, 10u
            kind = TokenKind::Number;
        } else if (isIdentStart(c)) {
            while (j < n && isIdentChar(s[j])) ++j;
            kind = keywords_.contains(s.substr(i, j - i)) ? TokenKind::Keyword
                                                           : TokenKind::Identifier;
        }

        out.push_back(Token{kind, s.substr(i, j - i)});
        i = j;
    }
    return out;
}

std::string SyntaxHighlighter::highlight(const std::string& line, bool color) const {
    if (!color) return line;

    std::string out;
    out.reserve(line.size() * 2);
    for (const Token& tok : tokenize(line)) {
        const char* code = colorFor(tok.kind);
        if (code) {
            out += code;
            out += tok.text;
            out += kReset;
        } else {
            out += tok.text;
        }
    }
    return out;
}

}  // namespace medit
