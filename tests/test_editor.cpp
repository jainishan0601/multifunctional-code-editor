#include <cstddef>
#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "medit/Editor.hpp"
#include "test_framework.hpp"

using medit::Editor;
using medit::Match;
using Lines = std::vector<std::string>;

namespace {

std::string readFile(const std::string& path) {
    std::ifstream in(path.c_str(), std::ios::binary);
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
}

void writeFile(const std::string& path, const std::string& data) {
    std::ofstream out(path.c_str(), std::ios::binary);
    out << data;
}

}  // namespace

TEST(editor_design_notes_scenario) {
    // The exact sequence from the design notes, checking both stacks at each step.
    Editor ed;
    ed.insertLine(0, "using namespace std;");
    ed.insertLine(1, "int main() {");
    ed.insertLine(2, "    int x = 10;");
    ed.insertLine(3, "    return 0;");
    ed.insertLine(4, "}");
    CHECK_EQ(ed.lineCount(), 5u);
    CHECK_EQ(ed.history().undoStack().size(), 5u);

    CHECK_EQ(ed.replaceInLine(2, "x", "count"), 1u);
    CHECK_EQ(*ed.lineAt(2), std::string("    int count = 10;"));

    CHECK(ed.deleteLine(3));
    CHECK(ed.lines() == (Lines{"using namespace std;", "int main() {", "    int count = 10;", "}"}));
    CHECK_EQ(ed.history().undoStack().size(), 7u);

    CHECK(ed.undo());  // restores "return 0;"
    CHECK_EQ(*ed.lineAt(3), std::string("    return 0;"));
    CHECK(ed.undo());  // line 2 back to x
    CHECK_EQ(*ed.lineAt(2), std::string("    int x = 10;"));
    CHECK_EQ(ed.history().redoStack().size(), 2u);

    CHECK(ed.redo());  // x -> count again
    CHECK_EQ(*ed.lineAt(2), std::string("    int count = 10;"));
    CHECK_EQ(ed.history().redoStack().size(), 1u);  // DELETE still redoable

    CHECK(ed.redo());
    CHECK_EQ(ed.lineCount(), 4u);
    CHECK(!ed.redo());
}

TEST(editor_rejects_invalid_indices_without_history) {
    Editor ed;
    CHECK(!ed.insertLine(1, "x"));
    CHECK(!ed.deleteLine(0));
    CHECK(!ed.setLine(0, "x"));
    CHECK_EQ(ed.replaceInLine(0, "a", "b"), 0u);
    CHECK(ed.lineAt(0) == nullptr);
    CHECK(!ed.canUndo());
    CHECK(!ed.undo());
    CHECK(!ed.redo());
}

TEST(editor_noops_do_not_consume_undo_steps) {
    Editor ed;
    ed.appendLine("abc");
    CHECK(!ed.setLine(0, "abc"));                  // same text
    CHECK_EQ(ed.replaceInLine(0, "zzz", "y"), 0u);  // not found
    CHECK_EQ(ed.replaceInLine(0, "b", "b"), 0u);    // replacement is identical
    CHECK_EQ(ed.replaceInLine(0, "", "y"), 0u);     // empty pattern
    CHECK_EQ(ed.replaceAll("zzz", "y"), 0u);
    CHECK_EQ(ed.history().undoStack().size(), 1u);
}

TEST(editor_new_action_clears_redo) {
    Editor ed;
    ed.appendLine("a");
    ed.appendLine("b");
    ed.undo();
    CHECK(ed.canRedo());
    ed.appendLine("c");
    CHECK(!ed.canRedo());
    CHECK(ed.lines() == (Lines{"a", "c"}));
}

TEST(editor_replace_all_is_one_undo_step) {
    Editor ed;
    ed.appendLine("int x = 1;");
    ed.appendLine("y = x + x;");
    ed.appendLine("nothing here");
    CHECK_EQ(ed.replaceAll("x", "value"), 3u);
    CHECK(ed.lines() == (Lines{"int value = 1;", "y = value + value;", "nothing here"}));

    CHECK(ed.undo());
    CHECK(ed.lines() == (Lines{"int x = 1;", "y = x + x;", "nothing here"}));
    CHECK(ed.redo());
    CHECK(ed.lines() == (Lines{"int value = 1;", "y = value + value;", "nothing here"}));
}

TEST(editor_replace_in_line_all_flag) {
    Editor ed;
    ed.appendLine("a a a");
    CHECK_EQ(ed.replaceInLine(0, "a", "b"), 1u);
    CHECK_EQ(*ed.lineAt(0), std::string("b a a"));
    CHECK_EQ(ed.replaceInLine(0, "a", "b", true), 2u);
    CHECK_EQ(*ed.lineAt(0), std::string("b b b"));
}

TEST(editor_find_reports_line_and_column) {
    Editor ed;
    ed.appendLine("foo bar foo");
    ed.appendLine("bar");
    ed.appendLine("foofoo");
    const std::vector<Match> hits = ed.find("foo");
    CHECK(hits == (std::vector<Match>{{0, 0}, {0, 8}, {2, 0}, {2, 3}}));
    CHECK(ed.find("").empty());
    CHECK(ed.find("baz").empty());
}

TEST(editor_text_and_stats) {
    Editor ed;
    ed.appendLine("int main() {");
    ed.appendLine("  return 0;");
    ed.appendLine("}");
    CHECK_EQ(ed.text(), std::string("int main() {\n  return 0;\n}"));
    const medit::DocumentStats s = ed.stats();
    CHECK_EQ(s.lines, 3u);
    CHECK_EQ(s.words, 6u);
    CHECK_EQ(s.characters, 24u);
}

TEST(editor_render_plain_with_line_numbers) {
    Editor ed;
    for (int i = 1; i <= 10; ++i) ed.appendLine(i == 1 ? "    int x;" : "y");
    std::ostringstream os;
    medit::RenderOptions opt;
    opt.color = false;
    opt.last = 1;
    ed.render(os, opt);
    CHECK_EQ(os.str(), std::string(" 1 |     int x;\n 2 | y\n"));
}

TEST(editor_save_and_load_round_trip) {
    const std::string path = "medit_test_roundtrip.tmp";
    Editor ed;
    ed.appendLine("first");
    ed.appendLine("    indented");
    ed.appendLine("");
    ed.appendLine("last");
    CHECK(ed.modified());
    CHECK(ed.save(path));
    CHECK(!ed.modified());
    CHECK_EQ(readFile(path), std::string("first\n    indented\n\nlast\n"));

    Editor other;
    other.appendLine("to be replaced");
    CHECK(other.load(path));
    CHECK(other.lines() == ed.lines());
    CHECK(!other.canUndo());  // loading starts a fresh history
    CHECK_EQ(other.path(), path);
    std::remove(path.c_str());
}

TEST(editor_preserves_crlf_line_endings) {
    const std::string path = "medit_test_crlf.tmp";
    writeFile(path, "a\r\nb\r\n");
    Editor ed;
    CHECK(ed.load(path));
    CHECK(ed.lines() == (Lines{"a", "b"}));
    ed.appendLine("c");
    CHECK(ed.save(path));
    CHECK_EQ(readFile(path), std::string("a\r\nb\r\nc\r\n"));
    std::remove(path.c_str());
}

TEST(editor_load_missing_file_reports_error) {
    Editor ed;
    ed.appendLine("keep me");
    std::string error;
    CHECK(!ed.load("this/file/does/not/exist.txt", &error));
    CHECK(!error.empty());
    CHECK(ed.lines() == (Lines{"keep me"}));  // document untouched on failure
}

TEST(editor_history_capacity_limits_undo) {
    Editor ed(3);
    for (int i = 0; i < 5; ++i) ed.appendLine("line");
    int undos = 0;
    while (ed.undo()) ++undos;
    CHECK_EQ(undos, 3);
    CHECK_EQ(ed.lineCount(), 2u);
}

// Property test: random edits, undos and redos are mirrored on a plain
// std::vector model with snapshot stacks. The editor must always agree.
TEST(editor_randomized_against_vector_model) {
    std::mt19937 rng(2024);
    const char* words[] = {"a", "b", "ab", "ba", "x", ""};
    auto word = [&]() { return std::string(words[rng() % 6]); };
    auto lineText = [&]() { return word() + " " + word() + word(); };

    Editor ed(100000);
    Lines model;
    std::vector<Lines> undoSnaps, redoSnaps;

    auto record = [&](const Lines& before) {
        if (before != model) {
            undoSnaps.push_back(before);
            redoSnaps.clear();
        }
    };

    for (int step = 0; step < 4000; ++step) {
        const Lines before = model;
        const std::size_t n = model.size();
        switch (rng() % 7) {
            case 0: {  // insert
                const std::size_t at = rng() % (n + 1);
                const std::string t = lineText();
                CHECK(ed.insertLine(at, t));
                model.insert(model.begin() + static_cast<std::ptrdiff_t>(at), t);
                record(before);
                break;
            }
            case 1: {  // delete
                if (n == 0) break;
                const std::size_t at = rng() % n;
                CHECK(ed.deleteLine(at));
                model.erase(model.begin() + static_cast<std::ptrdiff_t>(at));
                record(before);
                break;
            }
            case 2: {  // set line
                if (n == 0) break;
                const std::size_t at = rng() % n;
                const std::string t = lineText();
                CHECK_EQ(ed.setLine(at, t), model[at] != t);
                model[at] = t;
                record(before);
                break;
            }
            case 3: {  // replace first occurrence on a line
                if (n == 0) break;
                const std::size_t at = rng() % n;
                std::string from = word(), to = word();
                if (from.empty()) from = "a";
                ed.replaceInLine(at, from, to);
                const std::size_t pos = model[at].find(from);
                if (pos != std::string::npos) model[at].replace(pos, from.size(), to);
                record(before);
                break;
            }
            case 4: {  // replace all occurrences in the document
                std::string from = word(), to = word();
                if (from.empty()) from = "b";
                ed.replaceAll(from, to);
                for (std::string& s : model) {
                    std::string out;
                    std::size_t last = 0, pos;
                    while ((pos = s.find(from, last)) != std::string::npos) {
                        out.append(s, last, pos - last);
                        out += to;
                        last = pos + from.size();
                    }
                    out.append(s, last, std::string::npos);
                    s = out;
                }
                record(before);
                break;
            }
            case 5:  // undo
                CHECK_EQ(ed.undo(), !undoSnaps.empty());
                if (!undoSnaps.empty()) {
                    redoSnaps.push_back(model);
                    model = undoSnaps.back();
                    undoSnaps.pop_back();
                }
                break;
            case 6:  // redo
                CHECK_EQ(ed.redo(), !redoSnaps.empty());
                if (!redoSnaps.empty()) {
                    undoSnaps.push_back(model);
                    model = redoSnaps.back();
                    redoSnaps.pop_back();
                }
                break;
        }
        CHECK(ed.lines() == model);
    }
}
