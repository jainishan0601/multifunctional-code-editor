#include "medit/Trie.hpp"

#include <algorithm>
#include <utility>

namespace medit {

Trie::Trie() : root_(new Node()) {}

bool Trie::insert(const std::string& word) {
    if (word.empty()) return false;

    Node* cur = root_.get();
    for (char ch : word) {
        auto it = cur->children.find(ch);
        if (it == cur->children.end()) {
            // Branch is missing: allocate it. Shared prefixes reuse existing nodes.
            it = cur->children.emplace(ch, std::unique_ptr<Node>(new Node())).first;
            ++nodes_;
        }
        cur = it->second.get();
    }
    if (cur->terminal) return false;
    cur->terminal = true;
    ++words_;
    return true;
}

bool Trie::remove(const std::string& word) {
    if (word.empty()) return false;

    // Record the path so we can prune bottom-up afterwards.
    std::vector<std::pair<Node*, char>> path;  // (parent, edge label)
    path.reserve(word.size());

    Node* cur = root_.get();
    for (char ch : word) {
        auto it = cur->children.find(ch);
        if (it == cur->children.end()) return false;
        path.emplace_back(cur, ch);
        cur = it->second.get();
    }
    if (!cur->terminal) return false;

    cur->terminal = false;
    --words_;

    // Drop nodes that no longer lead to any word.
    for (auto it = path.rbegin(); it != path.rend(); ++it) {
        Node* parent = it->first;
        Node* child = parent->children[it->second].get();
        if (child->terminal || !child->children.empty()) break;
        parent->children.erase(it->second);
        --nodes_;
    }
    return true;
}

const Trie::Node* Trie::walk(const std::string& key) const {
    const Node* cur = root_.get();
    for (char ch : key) {
        auto it = cur->children.find(ch);
        if (it == cur->children.end()) return nullptr;  // early exit
        cur = it->second.get();
    }
    return cur;
}

bool Trie::contains(const std::string& word) const {
    const Node* n = walk(word);
    return n != nullptr && n->terminal;
}

bool Trie::hasPrefix(const std::string& prefix) const { return walk(prefix) != nullptr; }

void Trie::collect(const Node* node, std::string& buffer, std::vector<std::string>& out) {
    if (node->terminal) out.push_back(buffer);
    for (const auto& kv : node->children) {
        buffer.push_back(kv.first);
        collect(kv.second.get(), buffer, out);
        buffer.pop_back();
    }
}

std::vector<std::string> Trie::withPrefix(const std::string& prefix, std::size_t limit) const {
    std::vector<std::string> out;
    const Node* start = walk(prefix);
    if (!start || limit == 0) return out;

    std::string buffer = prefix;
    collect(start, buffer, out);
    std::sort(out.begin(), out.end());
    if (out.size() > limit) out.resize(limit);
    return out;
}

}  // namespace medit
