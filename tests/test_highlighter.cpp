#include <random>
#include <string>
#include <vector>

#include "medit/SyntaxHighlighter.hpp"
#include "test_framework.hpp"

using medit::SyntaxHighlighter;
using medit::Token;
using medit::TokenKind;

namespace {

std::string join(const std::vector<Token>& tokens) {
    std::string s;
    for (const Token& t : tokens) s += t.text;
    return s;
}

std::vector<TokenKind> kindsOf(const std::vector<Token>& tokens, bool skipWhitespace = true) {
    std::vector<TokenKind> out;
    for (const Token& t : tokens) {
        if (skipWhitespace && t.kind == TokenKind::Whitespace) continue;
        out.push_back(t.kind);
    }
    return out;
}

const std::string kBlue = "\033[1;34m";
const std::string kReset = "\033[0m";

}  // namespace

TEST(highlighter_knows_cpp_keywords) {
    SyntaxHighlighter h;
    CHECK(h.isKeyword("int"));
    CHECK(h.isKeyword("return"));
    CHECK(h.isKeyword("namespace"));
    CHECK(h.isKeyword("static_cast"));
    CHECK(!h.isKeyword("integer"));
    CHECK(!h.isKeyword("main"));
    CHECK(!h.isKeyword("in"));
}

TEST(highlighter_classifies_tokens) {
    SyntaxHighlighter h;
    const auto tokens = h.tokenize("int x = 10; // set x");
    const std::vector<TokenKind> expected = {
        TokenKind::Keyword, TokenKind::Identifier, TokenKind::Punctuation,
        TokenKind::Number,  TokenKind::Punctuation, TokenKind::Comment};
    CHECK(kindsOf(tokens) == expected);
}

TEST(highlighter_preserves_text_exactly) {
    SyntaxHighlighter h;
    for (const char* line : {"    int x = 10;", "\tif (a) { return b; }", "(int)y", "main()",
                             "  # include <vector>", "s = \"a \\\" b\";", "", "   "}) {
        CHECK_EQ(join(h.tokenize(line)), std::string(line));
        CHECK_EQ(h.highlight(line, false), std::string(line));
    }
}

TEST(highlighter_keeps_indentation_and_order) {
    SyntaxHighlighter h;
    // The naive "split on whitespace" approach printed "(int)" as "int()".
    CHECK_EQ(h.highlight("    (int)y", true), "    (" + kBlue + "int" + kReset + ")y");
}

TEST(highlighter_ignores_keywords_inside_strings_and_comments) {
    SyntaxHighlighter h;
    const auto tokens = h.tokenize("s = \"int return\"; // for while");
    for (const Token& t : tokens) CHECK(t.kind != TokenKind::Keyword);
}

TEST(highlighter_preprocessor_and_numbers) {
    SyntaxHighlighter h;
    auto tokens = h.tokenize("#include <iostream>");
    CHECK(tokens.front().kind == TokenKind::Preprocessor);
    CHECK_EQ(tokens.front().text, std::string("#include"));

    tokens = h.tokenize("x = 3.14 + 0xFF + .5;");
    int numbers = 0;
    for (const Token& t : tokens) numbers += t.kind == TokenKind::Number ? 1 : 0;
    CHECK_EQ(numbers, 3);

    // '#' that is not first on the line is plain punctuation.
    tokens = h.tokenize("a # b");
    CHECK(tokens[2].kind == TokenKind::Punctuation);
}

TEST(highlighter_block_comment_and_unterminated_string) {
    SyntaxHighlighter h;
    auto tokens = h.tokenize("a /* int */ b");
    CHECK(kindsOf(tokens) ==
          (std::vector<TokenKind>{TokenKind::Identifier, TokenKind::Comment, TokenKind::Identifier}));
    tokens = h.tokenize("x = \"never closed");
    CHECK(tokens.back().kind == TokenKind::String);
}

TEST(highlighter_custom_keywords) {
    SyntaxHighlighter h;
    CHECK(!h.isKeyword("size_t"));
    CHECK(h.addKeyword("size_t"));
    CHECK(h.isKeyword("size_t"));
    CHECK(h.removeKeyword("size_t"));
    CHECK(!h.isKeyword("size_t"));
}

TEST(highlighter_round_trips_random_bytes) {
    // Includes bytes >= 0x80, which must not trip <cctype> undefined behaviour.
    SyntaxHighlighter h;
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> byte(1, 255);
    std::uniform_int_distribution<int> len(0, 40);
    for (int iter = 0; iter < 2000; ++iter) {
        std::string s(static_cast<std::size_t>(len(rng)), ' ');
        for (char& c : s) c = static_cast<char>(byte(rng));
        CHECK(join(h.tokenize(s)) == s);
    }
}
