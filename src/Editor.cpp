#include "medit/Editor.hpp"

#include <cassert>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <utility>

#include "medit/Kmp.hpp"

namespace medit {

namespace {

// Labels are shown to users, so they use 1-based line numbers.
std::string lineLabel(const char* action, std::size_t index) {
    std::ostringstream os;
    os << action << " line " << (index + 1);
    return os.str();
}

std::size_t digits(std::size_t n) {
    std::size_t d = 1;
    while (n >= 10) {
        n /= 10;
        ++d;
    }
    return d;
}

}  // namespace

Editor::Editor(std::size_t historyCapacity) : history_(historyCapacity) {}

// ---------------------------------------------------------------- queries

const std::string* Editor::lineAt(std::size_t index) const {
    const LineNode* n = lines_.node(index);
    return n ? &n->text : nullptr;
}

std::vector<std::string> Editor::lines() const {
    std::vector<std::string> out;
    out.reserve(lines_.size());
    for (const LineNode* n = lines_.head(); n; n = n->next) out.push_back(n->text);
    return out;
}

std::string Editor::text() const {
    std::string out;
    for (const LineNode* n = lines_.head(); n; n = n->next) {
        out += n->text;
        if (n->next) out += '\n';
    }
    return out;
}

DocumentStats Editor::stats() const {
    DocumentStats s;
    s.lines = lines_.size();
    for (const LineNode* n = lines_.head(); n; n = n->next) {
        s.characters += n->text.size();
        bool inWord = false;
        for (char c : n->text) {
            const bool blank = c == ' ' || c == '\t';
            if (!blank && !inWord) ++s.words;
            inWord = !blank;
        }
    }
    return s;
}

// ---------------------------------------------------------------- history plumbing

void Editor::commit(std::string label, std::vector<Command> commands) {
    history_.record(Transaction{std::move(label), std::move(commands)});
    modified_ = true;
}

// Applies one command forwards (redo direction) or backwards (undo direction)
// using only the history-free primitives.
bool Editor::apply(const Command& cmd, bool forward) {
    switch (cmd.type) {
        case ActionType::Insert:
            return forward ? lines_.insert(cmd.line, cmd.after) : lines_.erase(cmd.line);
        case ActionType::Delete:
            return forward ? lines_.erase(cmd.line) : lines_.insert(cmd.line, cmd.before);
        case ActionType::Replace: {
            LineNode* n = lines_.node(cmd.line);
            if (!n) return false;  // never dereference a stale index
            n->text = forward ? cmd.after : cmd.before;
            return true;
        }
    }
    return false;
}

bool Editor::undo() {
    if (!history_.canUndo()) return false;
    Transaction t = history_.popUndo();
    for (auto it = t.commands.rbegin(); it != t.commands.rend(); ++it) {
        const bool ok = apply(*it, /*forward=*/false);
        assert(ok && "history out of sync with document");
        (void)ok;
    }
    history_.pushRedo(std::move(t));
    modified_ = true;
    return true;
}

bool Editor::redo() {
    if (!history_.canRedo()) return false;
    Transaction t = history_.popRedo();
    for (const Command& cmd : t.commands) {
        const bool ok = apply(cmd, /*forward=*/true);
        assert(ok && "history out of sync with document");
        (void)ok;
    }
    history_.pushUndo(std::move(t));  // redo continues history; it does not clear it
    modified_ = true;
    return true;
}

// ---------------------------------------------------------------- edits

bool Editor::insertLine(std::size_t index, const std::string& text) {
    if (!lines_.insert(index, text)) return false;
    commit(lineLabel("insert", index), {Command{ActionType::Insert, index, std::string(), text}});
    return true;
}

bool Editor::appendLine(const std::string& text) { return insertLine(lines_.size(), text); }

bool Editor::deleteLine(std::size_t index) {
    std::string removed;
    if (!lines_.erase(index, &removed)) return false;
    commit(lineLabel("delete", index),
           {Command{ActionType::Delete, index, std::move(removed), std::string()}});
    return true;
}

bool Editor::setLine(std::size_t index, const std::string& text) {
    LineNode* n = lines_.node(index);
    if (!n || n->text == text) return false;  // no-op edits do not consume an undo step
    std::string before = n->text;
    n->text = text;
    commit(lineLabel("edit", index), {Command{ActionType::Replace, index, std::move(before), text}});
    return true;
}

std::size_t Editor::replaceInLine(std::size_t index, const std::string& from, const std::string& to,
                                  bool all) {
    LineNode* n = lines_.node(index);
    if (!n || from.empty()) return 0;

    std::size_t count = 0;
    std::string updated =
        KmpMatcher(from).replace(n->text, to, all ? KmpMatcher::unlimited : 1, &count);
    if (count == 0 || updated == n->text) return 0;

    std::string before = std::move(n->text);
    n->text = updated;
    commit(lineLabel("replace on", index),
           {Command{ActionType::Replace, index, std::move(before), std::move(updated)}});
    return count;
}

std::size_t Editor::replaceAll(const std::string& from, const std::string& to) {
    if (from.empty()) return 0;

    const KmpMatcher matcher(from);  // LPS table built once for the whole document
    std::vector<Command> commands;
    std::size_t total = 0;
    std::size_t index = 0;

    for (LineNode* n = lines_.head(); n; n = n->next, ++index) {
        std::size_t count = 0;
        std::string updated = matcher.replace(n->text, to, KmpMatcher::unlimited, &count);
        if (count == 0 || updated == n->text) continue;
        total += count;
        commands.push_back(Command{ActionType::Replace, index, std::move(n->text), updated});
        n->text = std::move(updated);
    }

    if (!commands.empty()) {
        std::ostringstream label;
        label << "replace all \"" << from << "\" (" << total << ")";
        commit(label.str(), std::move(commands));
    }
    return total;
}

// ---------------------------------------------------------------- search

std::vector<Match> Editor::find(const std::string& pattern) const {
    std::vector<Match> out;
    if (pattern.empty()) return out;

    const KmpMatcher matcher(pattern);
    std::size_t index = 0;
    for (const LineNode* n = lines_.head(); n; n = n->next, ++index) {
        for (std::size_t col : matcher.findAll(n->text)) out.push_back(Match{index, col});
    }
    return out;
}

// ---------------------------------------------------------------- files

bool Editor::load(const std::string& path, std::string* error) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open '" + path + "' for reading";
        return false;
    }

    LineList fresh;
    bool sawCrlf = false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
            sawCrlf = true;
        }
        fresh.pushBack(std::move(line));
        line.clear();
    }
    if (in.bad()) {
        if (error) *error = "error while reading '" + path + "'";
        return false;
    }

    lines_ = std::move(fresh);
    history_.clear();
    path_ = path;
    crlf_ = sawCrlf;
    modified_ = false;
    return true;
}

bool Editor::save(const std::string& path, std::string* error) {
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) *error = "cannot open '" + path + "' for writing";
        return false;
    }
    const char* eol = crlf_ ? "\r\n" : "\n";
    for (const LineNode* n = lines_.head(); n; n = n->next) out << n->text << eol;
    out.flush();
    if (!out) {
        if (error) *error = "error while writing '" + path + "'";
        return false;
    }
    path_ = path;
    modified_ = false;
    return true;
}

// ---------------------------------------------------------------- presentation

void Editor::render(std::ostream& out, const RenderOptions& options) const {
    if (lines_.empty() || options.first >= lines_.size()) return;

    const std::size_t last = options.last < lines_.size() ? options.last : lines_.size() - 1;
    const int width = static_cast<int>(digits(lines_.size()));

    std::size_t index = options.first;
    for (const LineNode* n = lines_.node(index); n && index <= last; n = n->next, ++index) {
        if (options.lineNumbers) {
            if (options.color) out << "\033[90m";
            out << std::setw(width) << (index + 1) << " | ";
            if (options.color) out << "\033[0m";
        }
        out << highlighter_.highlight(n->text, options.color) << '\n';
    }
}

}  // namespace medit
