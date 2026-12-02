// Editor — the text-editing engine that ties the data structures together:
//
//   LineList (doubly linked list)  stores the document
//   History  (two bounded stacks)  undo / redo of every edit
//   KmpMatcher                     find and search-and-replace
//   SyntaxHighlighter (Trie)       keyword colouring when rendering
//
// Every mutation goes through two history-free primitives (insert / erase on the
// list, or a direct text swap) and is recorded as a Transaction. undo() and redo()
// replay the stored commands through the same primitives, so they never create new
// history entries themselves.
//
// All line indices in this API are 0-based.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <limits>
#include <string>
#include <vector>

#include "medit/History.hpp"
#include "medit/LineList.hpp"
#include "medit/SyntaxHighlighter.hpp"

namespace medit {

struct Match {
    std::size_t line;
    std::size_t column;

    bool operator==(const Match& o) const { return line == o.line && column == o.column; }
};

struct RenderOptions {
    bool color = true;
    bool lineNumbers = true;
    std::size_t first = 0;                                    // first line to print
    std::size_t last = std::numeric_limits<std::size_t>::max();  // last line (inclusive)
};

struct DocumentStats {
    std::size_t lines = 0;
    std::size_t characters = 0;  // excluding line breaks
    std::size_t words = 0;       // whitespace-separated
};

class Editor {
public:
    explicit Editor(std::size_t historyCapacity = History::kDefaultCapacity);

    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    // ---- queries -------------------------------------------------------------
    std::size_t lineCount() const noexcept { return lines_.size(); }
    bool empty() const noexcept { return lines_.empty(); }
    const std::string* lineAt(std::size_t index) const;  // nullptr if out of range
    std::vector<std::string> lines() const;
    std::string text() const;  // lines joined with '\n'
    DocumentStats stats() const;

    // ---- edits (each one is a single undo step) -------------------------------
    bool insertLine(std::size_t index, const std::string& text);  // index in [0, lineCount()]
    bool appendLine(const std::string& text);
    bool deleteLine(std::size_t index);
    bool setLine(std::size_t index, const std::string& text);  // false if unchanged

    // Replaces the first (or every, if `all`) occurrence of `from` on one line.
    // Returns the number of replacements; 0 means nothing changed.
    std::size_t replaceInLine(std::size_t index, const std::string& from, const std::string& to,
                              bool all = false);

    // Replaces every occurrence in the whole document as ONE undo step.
    std::size_t replaceAll(const std::string& from, const std::string& to);

    // ---- search ----------------------------------------------------------------
    std::vector<Match> find(const std::string& pattern) const;

    // ---- history ---------------------------------------------------------------
    bool undo();
    bool redo();
    bool canUndo() const noexcept { return history_.canUndo(); }
    bool canRedo() const noexcept { return history_.canRedo(); }
    const History& history() const noexcept { return history_; }
    void setHistoryCapacity(std::size_t capacity) { history_.setCapacity(capacity); }

    // ---- files -----------------------------------------------------------------
    // load() replaces the document and clears history. CRLF files are detected and
    // saved back with CRLF.
    bool load(const std::string& path, std::string* error = nullptr);
    bool save(const std::string& path, std::string* error = nullptr);
    const std::string& path() const noexcept { return path_; }
    bool modified() const noexcept { return modified_; }

    // ---- presentation ----------------------------------------------------------
    void render(std::ostream& out, const RenderOptions& options = RenderOptions()) const;
    SyntaxHighlighter& highlighter() noexcept { return highlighter_; }
    const SyntaxHighlighter& highlighter() const noexcept { return highlighter_; }

private:
    void commit(std::string label, std::vector<Command> commands);
    bool apply(const Command& cmd, bool forward);

    LineList lines_;
    History history_;
    SyntaxHighlighter highlighter_;
    std::string path_;
    bool modified_ = false;
    bool crlf_ = false;
};

}  // namespace medit
