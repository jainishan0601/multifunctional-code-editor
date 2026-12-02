# medit — Multifunctional Code Editor in C++

[![CI](https://github.com/<your-username>/medit/actions/workflows/ci.yml/badge.svg)](https://github.com/<your-username>/medit/actions/workflows/ci.yml)
![C++14](https://img.shields.io/badge/C%2B%2B-14-blue.svg)
![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)

A command-line code editor whose core is built from classic data structures.
Each feature runs on a structure picked for it:

| Feature | Data structure / algorithm | Why |
|---|---|---|
| Text storage & editing | **Doubly linked list** of lines | O(1) splice once a line is found; walks from the nearer end |
| Undo / Redo | **Two stacks** of `Command` objects (Command pattern) | LIFO order is exactly undo semantics |
| Syntax highlighting & keyword completion | **Trie** (prefix tree) | Keyword lookup in O(L), independent of the number of keywords |
| Find / search-and-replace | **KMP** (Knuth–Morris–Pratt) | O(n + m) matching; the text pointer never moves backwards |

No third-party dependencies: only the C++ standard library. It builds with GCC ≥ 6, Clang and MSVC.

---

## Demo

```text
$ medit --demo
medit> show
1 | #include <iostream>
2 | using namespace std;
3 | int main() {
4 |     int x = 10;  // counter
5 |     cout << "x = " << x << endl;
6 |     return 0;
7 | }

medit> find x
  4:9      int x = 10;  // counter
  5:14      cout << "x = " << x << endl;
  5:23      cout << "x = " << x << endl;
3 matches.

medit> replaceall "x" "count"
Replaced 3 occurrences.

medit> delete 6
Deleted line 6.

medit> undo
Undid: delete line 6

medit> undo
Undid: replace all "x" (3)        <- one step, even though it touched two lines

medit> redo
Redid: replace all "x" (3)

medit> complete con
concept  const  const_cast  consteval  constexpr  constinit  continue
```

In a real terminal, keywords are bold blue, strings green, numbers magenta, comments grey,
preprocessor directives cyan, and `find` shows each match in reverse video.

---

## Architecture

```mermaid
flowchart LR
    CLI["main.cpp<br/>REPL / script runner"] --> E[Editor]
    E --> L["LineList<br/>doubly linked list"]
    E --> H["History<br/>undo + redo BoundedStacks"]
    E --> K["KmpMatcher<br/>find / replace"]
    E --> S[SyntaxHighlighter]
    S --> T["Trie<br/>keyword set"]
```

All edits reduce to a few **history-free primitives**: `LineList::insert`, `LineList::erase`,
and swapping a line's text. Each public edit (`insertLine`, `deleteLine`, `setLine`,
`replaceInLine`, `replaceAll`) calls a primitive and then records a `Transaction`:

```cpp
enum class ActionType { Insert, Delete, Replace };

struct Command     { ActionType type; std::size_t line; std::string before, after; };
struct Transaction { std::string label; std::vector<Command> commands; };
```

Each command stores the state both **before** and **after** the change, so the same object
works for undo and redo:

* **undo** pops a transaction from the undo stack, applies the inverse of each command in
  reverse order, and pushes it onto the redo stack.
* **redo** does the mirror image and does *not* clear the undo stack.
* A **new edit** clears the redo stack: once you change something after undoing, the
  undone future can't be reached any more.

Undo/redo only call the primitives, so replaying history never creates new history.
A transaction can hold many commands, so a document-wide `replaceall` is undone in a
single step.

### Complexity

| Operation | Time | Notes |
|---|---|---|
| `Trie::contains` / `insert` | O(L) | L = word length |
| `Trie::withPrefix` | O(P + K log K) | P = subtree size, K = results (sorted) |
| `kmp::buildLps` | O(m) | m = pattern length |
| `KmpMatcher::findAll` / `replace` | O(n + m) | LPS table is built once and reused for every line |
| `LineList::node(k)` | O(min(k, n − k)) | walks from the head or the tail, whichever is closer |
| `LineList::insert` / `erase` | O(1) splice | plus the walk to reach the line |
| `undo` / `redo` | O(c · k) | c = commands in the transaction |
| `render` | O(total characters) | one trie lookup per identifier |

Space: O(text) for the document, O(Σ keyword lengths) for the trie, and O(capacity) for
history. Both stacks are **bounded** (1000 transactions by default) and drop the oldest entry
when full.

---

## Building

### CMake (Linux, macOS, Windows)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Options: `-DMEDIT_BUILD_TESTS=OFF`, `-DMEDIT_BUILD_BENCHMARKS=OFF`,
`-DMEDIT_SANITIZE=ON` (AddressSanitizer + UndefinedBehaviorSanitizer, GCC/Clang).

### Make (Linux, macOS, MSYS2)

```bash
make          # build/medit
make test     # unit tests
make demo     # scripted demonstration
make bench    # benchmarks
```

### Windows without CMake (MinGW g++)

```powershell
.\scripts\build.ps1 -Test     # builds build\medit.exe, medit_tests.exe, medit_bench.exe and runs tests
.\scripts\build.ps1 -Demo
```

---

## Usage

```text
medit [--no-color | --color] [file]
medit --demo
medit file.cpp < commands.txt        # run a script; commands are read from stdin
```

Line numbers are **1-based**. Text arguments are taken verbatim, so indentation is kept
(`append     return 0;` appends a line indented by four spaces).

| Command | Alias | Description |
|---|---|---|
| `show [from] [to]` | `p` | Print the document (or a range) with syntax highlighting |
| `append <text>` | `a` | Add a line at the end |
| `insert <n> <text>` | `i` | Insert a line so it becomes line *n* |
| `edit <n> <text>` | `e` | Overwrite line *n* |
| `delete <n>` | `d` | Delete line *n* |
| `find <pattern>` | `f` | List every match with line:column (KMP) |
| `replace <n> "old" "new"` | `s` | Replace the first match on line *n* |
| `replaceall "old" "new" [n]` | `S` | Replace every match in line *n*, or in the whole document |
| `undo` / `redo` | `u` / `r` | Step backwards / forwards through history |
| `history` | | Show both stacks, newest first |
| `complete <prefix>` | `c` | Keyword suggestions from the trie |
| `keyword <word>` | | Add a keyword to the highlighter |
| `tokens <text>` | | Show how the highlighter tokenizes a line |
| `open <file>` / `save [file]` | `o` / `w` | Load / write a file (CRLF files stay CRLF) |
| `stats` | | Lines, words, characters, history depth, trie size |
| `color on\|off` | | Toggle ANSI colours |
| `quit` | `q` | Exit (asks again if there are unsaved changes) |

Inside quoted arguments, `\"` and `\\` are escapes. Lines starting with `#` in a script are
comments. See [`examples/refactor.txt`](examples/refactor.txt) for a full scripted session:

```bash
build/medit --no-color examples/sample.cpp < examples/refactor.txt
```

### Using the engine as a library

```cpp
#include "medit/Editor.hpp"

medit::Editor ed;                       // 0-based indices in the API
ed.appendLine("int x = 10;");
ed.appendLine("return x;");
ed.replaceAll("x", "count");            // one undo step
ed.undo();                              // both lines restored
for (const medit::Match& m : ed.find("x"))
    std::cout << m.line << ':' << m.column << '\n';
ed.render(std::cout);                   // highlighted, with line numbers
```

---

## Benchmarks

`medit_bench` shows why each structure was chosen. Results from one run (MinGW g++ 6.3,
`-O2`, Windows 11). Your numbers will differ.

| Benchmark | Baseline | medit | Speed-up |
|---|---|---|---|
| Adversarial search: 2M-char text, 2001-char pattern | naive scan: 923 ms | KMP: 3 ms | ~300× |
| Keyword lookup for 2M tokens | linear scan over keywords: 110 ms | trie: 36 ms | ~3× |
| 20k line inserts near the top of a file | `std::vector` shift: 172 ms | linked-list splice: 1.6 ms | ~100× |

---

## Testing

`tests/` holds 52 unit tests (about 15,000 checks) on a small built-in test harness:

* **LineList**: all four insert cases, erase at head/middle/tail/only-node, and forward/backward
  link consistency after every change.
* **Trie**: prefix sharing (node counts), exact match vs prefix, sorted completion, and remove
  with pruning.
* **KMP**: textbook LPS tables, overlapping vs non-overlapping matches, and a **randomized
  cross-check against `std::string::find`** (3,000 cases).
* **History**: LIFO order, eviction from bounded stacks, and redo invalidation.
* **SyntaxHighlighter**: token classes, byte-exact round-trips (including random bytes ≥ 0x80),
  and keywords inside strings or comments left unhighlighted.
* **Editor**: the reference undo/redo scenario, file round-trips and CRLF, and a
  **randomized model test**: 4,000 random edits, undos and redos run against both the editor
  and a plain `std::vector` with snapshot stacks, which must agree after every step.

CI builds and tests on Ubuntu, macOS and Windows. It also runs the suite under
AddressSanitizer and UndefinedBehaviorSanitizer to catch leaks and memory errors.

---

## Design notes: hardening over a naive implementation

A single-file version of this design (raw `new`/`delete`, `std::stack`, unscoped enum) has
several defects. This project fixes them:

| Problem in the naive version | Fix here |
|---|---|
| No destructors: every `TrieNode` and `LineNode` leaked | `LineList` frees its nodes in its destructor; trie children are `std::unique_ptr` |
| Rule-of-three violation: copying the editor double-frees | Copy operations deleted; `LineList` gets safe move operations |
| `undo`/`redo` dereferenced `getLineNode()` without a null check | `Editor::apply` checks every lookup |
| `isalnum(char)` is undefined behaviour for bytes ≥ 0x80 | All `<cctype>` calls go through `unsigned char` |
| Highlighting split on whitespace: indentation lost, `(int)` printed as `int()` | A real tokenizer whose tokens always join back to the exact original line |
| Search-and-replace only replaced the first match | First match, all in a line, or all in the document |
| Unscoped `enum ActionType` (clashes with the `DELETE` macro on Windows) | `enum class ActionType` |
| Unbounded history | `BoundedStack` with a configurable capacity |
| Multi-line operations would need many undo steps | `Transaction` groups commands into one undo step |
| Reaching line *k* always walked from the head | Walks from whichever end is closer |

---

## Project layout

```text
medit/
├── include/medit/        public headers
│   ├── Editor.hpp            editing engine (ties everything together)
│   ├── LineList.hpp          doubly linked list of lines
│   ├── History.hpp           Command, Transaction, BoundedStack, History
│   ├── Kmp.hpp               KMP matcher + free-function helpers
│   ├── Trie.hpp              prefix tree
│   └── SyntaxHighlighter.hpp tokenizer + ANSI highlighting
├── src/                  implementations + main.cpp (CLI)
├── tests/                unit tests and the tiny test harness
├── bench/                micro-benchmarks
├── examples/             sample source file and editing script
├── scripts/build.ps1     Windows build without CMake
├── CMakeLists.txt  Makefile  .github/workflows/ci.yml
```

## Roadmap

- Full-screen TUI mode (cursor movement, live highlighting as you type)
- Multi-line block comments carried across lines
- Regex search alongside KMP
- Piece table or rope as an alternative buffer, with benchmarks

## License

[MIT](LICENSE)
