// LineList — the document buffer: a doubly linked list with one node per line.
//
// Why a linked list? Splicing a line in or out is O(1) once the node is found,
// whereas std::vector<std::string> would shift every following line. Locating a
// node walks from whichever end (head or tail) is closer, so the cost of reaching
// line k is O(min(k, n - k)).
#pragma once

#include <cstddef>
#include <string>
#include <utility>

namespace medit {

struct LineNode {
    std::string text;
    LineNode* prev = nullptr;
    LineNode* next = nullptr;

    explicit LineNode(std::string t) : text(std::move(t)) {}
};

class LineList {
public:
    LineList() = default;
    ~LineList();

    // The list owns raw heap nodes, so copying would double-free. Moving is fine.
    LineList(const LineList&) = delete;
    LineList& operator=(const LineList&) = delete;
    LineList(LineList&& other) noexcept;
    LineList& operator=(LineList&& other) noexcept;

    std::size_t size() const noexcept { return count_; }
    bool empty() const noexcept { return count_ == 0; }

    LineNode* head() const noexcept { return head_; }
    LineNode* tail() const noexcept { return tail_; }

    // Returns the node at `index`, or nullptr when out of range.
    LineNode* node(std::size_t index) const noexcept;

    // Inserts `text` so that it becomes line `index`. Valid range: [0, size()].
    bool insert(std::size_t index, std::string text);
    void pushBack(std::string text);

    // Unlinks and frees line `index`. Its text is moved into `removed` if given.
    bool erase(std::size_t index, std::string* removed = nullptr);

    void clear() noexcept;

private:
    LineNode* head_ = nullptr;
    LineNode* tail_ = nullptr;
    std::size_t count_ = 0;
};

}  // namespace medit
