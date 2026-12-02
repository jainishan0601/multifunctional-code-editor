// medit — interactive command-line front end for the editing engine.
//
// Reads one command per line from stdin, so it works both interactively and with
// piped scripts:   medit file.cpp < commands.txt
// Line numbers shown to and typed by the user are 1-based.

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "medit/Editor.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#endif

namespace {

const char* const kVersion = "1.0.0";

// ------------------------------------------------------------------ terminal

bool stdinIsInteractive() {
#ifdef _WIN32
    DWORD mode = 0;
    return GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

// Returns true if stdout can display ANSI colour codes.
bool enableAnsiColors() {
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (!GetConsoleMode(out, &mode)) return false;  // redirected to a file/pipe
    SetConsoleOutputCP(CP_UTF8);
    return SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
    const char* term = std::getenv("TERM");
    return isatty(STDOUT_FILENO) != 0 && term && std::string(term) != "dumb";
#endif
}

// ------------------------------------------------------------------ parsing helpers

std::string trim(const std::string& s) {
    const std::size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return std::string();
    const std::size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// Splits "word rest of line" into the first word and the remainder. Exactly one
// separating space is consumed, so indentation in the remainder is preserved.
void splitFirst(const std::string& s, std::string& first, std::string& rest) {
    const std::size_t b = s.find_first_not_of(" \t");
    if (b == std::string::npos) {
        first.clear();
        rest.clear();
        return;
    }
    const std::size_t e = s.find_first_of(" \t", b);
    if (e == std::string::npos) {
        first = s.substr(b);
        rest.clear();
        return;
    }
    first = s.substr(b, e - b);
    rest = s.substr(e + 1);
}

// Parses a positive decimal integer (no sign, no trailing garbage).
bool parseNumber(const std::string& s, std::size_t& out) {
    if (s.empty() || s.size() > 18) return false;
    std::size_t value = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<std::size_t>(c - '0');
    }
    out = value;
    return true;
}

// Parses a 1-based line number typed by the user into a 0-based index.
bool parseLine(const std::string& s, std::size_t& index) {
    std::size_t n = 0;
    if (!parseNumber(s, n) || n == 0) return false;
    index = n - 1;
    return true;
}

// Splits arguments on whitespace; "double quotes" group words and support \" and \\.
bool parseArgs(const std::string& s, std::vector<std::string>& out, std::string& error) {
    out.clear();
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        if (i >= s.size()) break;

        std::string arg;
        if (s[i] == '"') {
            ++i;
            bool closed = false;
            while (i < s.size()) {
                if (s[i] == '\\' && i + 1 < s.size() && (s[i + 1] == '"' || s[i + 1] == '\\')) {
                    arg += s[i + 1];
                    i += 2;
                } else if (s[i] == '"') {
                    ++i;
                    closed = true;
                    break;
                } else {
                    arg += s[i++];
                }
            }
            if (!closed) {
                error = "unterminated quote";
                return false;
            }
        } else {
            while (i < s.size() && s[i] != ' ' && s[i] != '\t') arg += s[i++];
        }
        out.push_back(arg);
    }
    return true;
}

std::string plural(std::size_t n, const char* word) {
    std::ostringstream os;
    os << n << ' ' << word << (n == 1 ? "" : "s");
    return os.str();
}

// ------------------------------------------------------------------ REPL

class Repl {
public:
    Repl(medit::Editor& editor, bool color, bool interactive)
        : ed_(editor), color_(color), interactive_(interactive) {}

    int run(std::istream& in) {
        if (interactive_) {
            std::cout << "medit " << kVersion << " - type 'help' for commands, 'quit' to exit.\n";
        }
        std::string line;
        bool first = true;
        while (true) {
            if (interactive_) std::cout << (color_ ? "\033[1;32mmedit>\033[0m " : "medit> ") << std::flush;
            if (!std::getline(in, line)) break;
            // Some shells (e.g. Windows PowerShell 5) prefix piped input with a UTF-8 BOM.
            if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            first = false;
            if (!execute(line)) break;
        }
        return 0;
    }

    // Prints the command like a prompt, then runs it. Used by --demo.
    bool echoAndExecute(const std::string& line) {
        std::cout << (color_ ? "\033[1;32mmedit>\033[0m " : "medit> ") << line << '\n';
        return execute(line);
    }

    // Returns false when the session should end.
    bool execute(const std::string& raw) {
        std::string cmd, rest;
        splitFirst(raw, cmd, rest);
        if (cmd.empty() || cmd[0] == '#') return true;  // blank line or comment
        if (cmd != "quit" && cmd != "q" && cmd != "exit") quitArmed_ = false;

        if (cmd == "help" || cmd == "h" || cmd == "?") help();
        else if (cmd == "show" || cmd == "p" || cmd == "print") show(rest);
        else if (cmd == "append" || cmd == "a") append(rest);
        else if (cmd == "insert" || cmd == "i") insert(rest);
        else if (cmd == "edit" || cmd == "e") edit(rest);
        else if (cmd == "delete" || cmd == "d") remove(rest);
        else if (cmd == "find" || cmd == "f") find(rest);
        else if (cmd == "replace" || cmd == "s") replace(rest, false);
        else if (cmd == "replaceall" || cmd == "S") replace(rest, true);
        else if (cmd == "undo" || cmd == "u") undo();
        else if (cmd == "redo" || cmd == "r") redo();
        else if (cmd == "history") history();
        else if (cmd == "complete" || cmd == "c") complete(rest);
        else if (cmd == "keyword") keyword(rest);
        else if (cmd == "tokens") tokens(rest);
        else if (cmd == "open" || cmd == "o") open(rest);
        else if (cmd == "save" || cmd == "w") save(rest);
        else if (cmd == "stats") stats();
        else if (cmd == "color") colorCmd(rest);
        else if (cmd == "quit" || cmd == "q" || cmd == "exit") return !quitRequested();
        else err("unknown command '" + cmd + "' (type 'help')");
        return true;
    }

private:
    void ok(const std::string& msg) { std::cout << msg << '\n'; }
    void err(const std::string& msg) {
        std::cout << (color_ ? "\033[31merror:\033[0m " : "error: ") << msg << '\n';
    }

    void help() {
        std::cout <<
            "Line numbers are 1-based. Text arguments are taken verbatim (indentation kept).\n"
            "\n"
            "  show [from] [to]              print the document with syntax highlighting   (p)\n"
            "  append <text>                 add a line at the end                         (a)\n"
            "  insert <n> <text>             insert a line so it becomes line n            (i)\n"
            "  edit <n> <text>               overwrite line n                              (e)\n"
            "  delete <n>                    delete line n                                 (d)\n"
            "  find <pattern>                list every match (KMP)                        (f)\n"
            "  replace <n> \"old\" \"new\"       replace first match on line n                 (s)\n"
            "  replaceall \"old\" \"new\" [n]    replace every match (in line n or everywhere) (S)\n"
            "  undo / redo                   step through history                       (u / r)\n"
            "  history                       list the undo and redo stacks\n"
            "  complete <prefix>             keyword suggestions from the trie             (c)\n"
            "  keyword <word>                add a keyword to the highlighter\n"
            "  tokens <text>                 show how the highlighter tokenizes text\n"
            "  open <file> / save [file]     load or write a file                      (o / w)\n"
            "  stats                         line, word and character counts\n"
            "  color on|off                  toggle ANSI colours\n"
            "  quit                          exit                                          (q)\n";
    }

    void show(const std::string& rest) {
        if (ed_.empty()) {
            ok("(empty document)");
            return;
        }
        std::vector<std::string> args;
        std::string e;
        parseArgs(rest, args, e);
        medit::RenderOptions opt;
        opt.color = color_;
        if (!args.empty() && !parseLine(args[0], opt.first)) return err("bad line number");
        if (args.size() > 1 && !parseLine(args[1], opt.last)) return err("bad line number");
        if (args.size() == 1) opt.last = opt.first;
        if (opt.first >= ed_.lineCount()) return err("line out of range");
        ed_.render(std::cout, opt);
    }

    void append(const std::string& text) {
        ed_.appendLine(text);
        std::ostringstream os;
        os << "Appended line " << ed_.lineCount() << '.';
        ok(os.str());
    }

    void insert(const std::string& rest) {
        std::string num, text;
        splitFirst(rest, num, text);
        std::size_t idx = 0;
        if (!parseLine(num, idx)) return err("usage: insert <n> <text>");
        if (!ed_.insertLine(idx, text)) {
            std::ostringstream os;
            os << "line must be between 1 and " << ed_.lineCount() + 1;
            return err(os.str());
        }
        ok("Inserted line " + num + '.');
    }

    void edit(const std::string& rest) {
        std::string num, text;
        splitFirst(rest, num, text);
        std::size_t idx = 0;
        if (!parseLine(num, idx)) return err("usage: edit <n> <text>");
        if (idx >= ed_.lineCount()) return err("line out of range");
        if (!ed_.setLine(idx, text)) return ok("Line unchanged.");
        ok("Edited line " + num + '.');
    }

    void remove(const std::string& rest) {
        std::size_t idx = 0;
        if (!parseLine(trim(rest), idx)) return err("usage: delete <n>");
        if (!ed_.deleteLine(idx)) return err("line out of range");
        ok("Deleted line " + trim(rest) + '.');
    }

    void find(const std::string& pattern) {
        if (pattern.empty()) return err("usage: find <pattern>");
        const std::vector<medit::Match> hits = ed_.find(pattern);
        if (hits.empty()) return ok("No matches.");

        for (const medit::Match& m : hits) {
            const std::string& line = *ed_.lineAt(m.line);
            std::cout << "  " << (m.line + 1) << ':' << (m.column + 1) << "  ";
            if (color_) {
                std::cout << line.substr(0, m.column) << "\033[7m" << line.substr(m.column, pattern.size())
                          << "\033[0m" << line.substr(m.column + pattern.size()) << '\n';
            } else {
                std::cout << line << '\n';
            }
        }
        std::ostringstream os;
        os << hits.size() << (hits.size() == 1 ? " match." : " matches.");
        ok(os.str());
    }

    void replace(const std::string& rest, bool all) {
        std::vector<std::string> args;
        std::string e;
        if (!parseArgs(rest, args, e)) return err(e);

        if (!all) {
            std::size_t idx = 0;
            if (args.size() != 3 || !parseLine(args[0], idx))
                return err("usage: replace <n> \"old\" \"new\"");
            if (idx >= ed_.lineCount()) return err("line out of range");
            if (args[1].empty()) return err("search pattern must not be empty");
            const std::size_t n = ed_.replaceInLine(idx, args[1], args[2], false);
            if (n == 0) return ok("Pattern not found on line " + args[0] + '.');
            return ok("Replaced 1 occurrence on line " + args[0] + '.');
        }

        if (args.size() < 2 || args.size() > 3) return err("usage: replaceall \"old\" \"new\" [n]");
        if (args[0].empty()) return err("search pattern must not be empty");
        std::size_t n = 0;
        if (args.size() == 3) {
            std::size_t idx = 0;
            if (!parseLine(args[2], idx)) return err("bad line number");
            if (idx >= ed_.lineCount()) return err("line out of range");
            n = ed_.replaceInLine(idx, args[0], args[1], true);
        } else {
            n = ed_.replaceAll(args[0], args[1]);
        }
        if (n == 0) return ok("Pattern not found.");
        ok("Replaced " + plural(n, "occurrence") + '.');
    }

    void undo() {
        if (!ed_.canUndo()) return ok("Nothing to undo.");
        const std::string label = ed_.history().undoStack().top().label;
        ed_.undo();
        ok("Undid: " + label);
    }

    void redo() {
        if (!ed_.canRedo()) return ok("Nothing to redo.");
        const std::string label = ed_.history().redoStack().top().label;
        ed_.redo();
        ok("Redid: " + label);
    }

    void history() {
        const medit::BoundedStack<medit::Transaction>& u = ed_.history().undoStack();
        const medit::BoundedStack<medit::Transaction>& r = ed_.history().redoStack();
        std::cout << "Undo stack (" << u.size() << "/" << u.capacity() << ", newest first):\n";
        if (u.empty()) std::cout << "  (empty)\n";
        for (std::size_t i = 0; i < u.size(); ++i) std::cout << "  " << u.fromTop(i).label << '\n';
        std::cout << "Redo stack (" << r.size() << ", newest first):\n";
        if (r.empty()) std::cout << "  (empty)\n";
        for (std::size_t i = 0; i < r.size(); ++i) std::cout << "  " << r.fromTop(i).label << '\n';
    }

    void complete(const std::string& rest) {
        const std::string prefix = trim(rest);
        const std::vector<std::string> words = ed_.highlighter().keywords().withPrefix(prefix, 25);
        if (words.empty()) return ok("No keywords start with '" + prefix + "'.");
        for (std::size_t i = 0; i < words.size(); ++i) std::cout << (i ? "  " : "") << words[i];
        std::cout << '\n';
    }

    void keyword(const std::string& rest) {
        const std::string word = trim(rest);
        if (word.empty()) return err("usage: keyword <word>");
        if (ed_.highlighter().addKeyword(word)) ok("Added keyword '" + word + "'.");
        else ok("'" + word + "' is already a keyword.");
    }

    void tokens(const std::string& text) {
        for (const medit::Token& t : ed_.highlighter().tokenize(text)) {
            std::cout << "  " << medit::toString(t.kind) << "  [" << t.text << "]\n";
        }
    }

    void open(const std::string& rest) {
        const std::string path = trim(rest);
        if (path.empty()) return err("usage: open <file>");
        std::string e;
        if (!ed_.load(path, &e)) return err(e);
        ok("Opened " + path + " (" + plural(ed_.lineCount(), "line") + ").");
    }

    void save(const std::string& rest) {
        std::string path = trim(rest);
        if (path.empty()) path = ed_.path();
        if (path.empty()) return err("usage: save <file>");
        std::string e;
        if (!ed_.save(path, &e)) return err(e);
        ok("Saved " + path + " (" + plural(ed_.lineCount(), "line") + ").");
    }

    void stats() {
        const medit::DocumentStats s = ed_.stats();
        std::cout << "  lines: " << s.lines << "  words: " << s.words << "  characters: " << s.characters
                  << "\n  undo steps: " << ed_.history().undoStack().size()
                  << "  redo steps: " << ed_.history().redoStack().size()
                  << "  keywords in trie: " << ed_.highlighter().keywords().size() << " ("
                  << ed_.highlighter().keywords().nodeCount() << " nodes)\n"
                  << "  file: " << (ed_.path().empty() ? "(none)" : ed_.path())
                  << (ed_.modified() ? " [modified]" : "") << '\n';
    }

    void colorCmd(const std::string& rest) {
        const std::string v = trim(rest);
        if (v == "on") color_ = true;
        else if (v == "off") color_ = false;
        else return err("usage: color on|off");
        ok(std::string("Colours ") + (color_ ? "on." : "off."));
    }

    bool quitRequested() {
        if (interactive_ && ed_.modified() && !quitArmed_) {
            quitArmed_ = true;
            ok("Unsaved changes. Type 'quit' again to discard them, or 'save <file>'.");
            return false;
        }
        return true;
    }

    medit::Editor& ed_;
    bool color_;
    bool interactive_;
    bool quitArmed_ = false;
};

// Mirrors the scenario walked through in the design notes: build a small program,
// rename a variable with KMP, delete a line, then exercise undo / redo.
int runDemo(bool color) {
    medit::Editor editor;
    Repl repl(editor, color, false);
    const char* const script[] = {
        "append #include <iostream>",
        "append using namespace std;",
        "append int main() {",
        "append     int x = 10;  // counter",
        "append     cout << \"x = \" << x << endl;",
        "append     return 0;",
        "append }",
        "show",
        "find x",
        "replaceall \"x\" \"count\"",
        "delete 6",
        "show",
        "undo",
        "undo",
        "redo",
        "show",
        "history",
        "complete con",
        "stats",
    };
    for (const char* line : script) {
        repl.echoAndExecute(line);
        std::cout << '\n';
    }
    return 0;
}

void usage() {
    std::cout << "usage: medit [options] [file]\n"
                 "\n"
                 "  file          open this file on start-up\n"
                 "  --demo        run a scripted demonstration\n"
                 "  --no-color    disable ANSI colours\n"
                 "  --color       force ANSI colours (e.g. when piping)\n"
                 "  --version     print the version\n"
                 "  --help        show this message\n"
                 "\n"
                 "Commands are read from stdin, so scripts can be piped in:\n"
                 "  medit main.cpp < edits.txt\n";
}

}  // namespace

int main(int argc, char** argv) {
    bool color = enableAnsiColors();
    bool demo = false;
    std::string file;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            usage();
            return 0;
        } else if (arg == "--version") {
            std::cout << "medit " << kVersion << '\n';
            return 0;
        } else if (arg == "--demo") {
            demo = true;
        } else if (arg == "--no-color") {
            color = false;
        } else if (arg == "--color") {
            color = true;
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "medit: unknown option '" << arg << "'\n";
            usage();
            return 2;
        } else {
            file = arg;
        }
    }

    if (demo) return runDemo(color);

    medit::Editor editor;
    const bool interactive = stdinIsInteractive();
    if (!file.empty()) {
        std::string error;
        if (!editor.load(file, &error)) {
            std::cerr << "medit: " << error << '\n';
            return 1;
        }
        if (interactive) std::cout << "Opened " << file << " (" << editor.lineCount() << " lines).\n";
    }

    Repl repl(editor, color, interactive);
    return repl.run(std::cin);
}
