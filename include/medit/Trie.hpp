// Trie (prefix tree) used for keyword lookup during syntax highlighting and for
// keyword auto-completion.
//
// Lookup cost is O(L) where L is the length of the queried word — independent of
// how many keywords are stored. Children are kept in a hash map, so any byte
// (letters, digits, '_', symbols) can appear in a key.
#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace medit {

class Trie {
public:
    Trie();

    // Nodes are owned through unique_ptr, so the trie is movable but not copyable.
    Trie(Trie&&) noexcept = default;
    Trie& operator=(Trie&&) noexcept = default;
    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    // Returns false if `word` is empty or already present.
    bool insert(const std::string& word);

    // Returns false if `word` was not present. Prunes branches no longer needed.
    bool remove(const std::string& word);

    // Exact match: "in" is not contained just because "int" is.
    bool contains(const std::string& word) const;

    // True if any stored word starts with `prefix` (the empty prefix always matches).
    bool hasPrefix(const std::string& prefix) const;

    // All stored words beginning with `prefix`, sorted, at most `limit` of them.
    std::vector<std::string> withPrefix(
        const std::string& prefix,
        std::size_t limit = std::numeric_limits<std::size_t>::max()) const;

    std::size_t size() const noexcept { return words_; }
    bool empty() const noexcept { return words_ == 0; }

    // Number of allocated nodes, including the root. Shows prefix sharing.
    std::size_t nodeCount() const noexcept { return nodes_; }

private:
    struct Node {
        std::unordered_map<char, std::unique_ptr<Node>> children;
        bool terminal = false;  // a stored word ends here
    };

    const Node* walk(const std::string& key) const;
    static void collect(const Node* node, std::string& buffer, std::vector<std::string>& out);

    std::unique_ptr<Node> root_;
    std::size_t words_ = 0;
    std::size_t nodes_ = 1;
};

}  // namespace medit
