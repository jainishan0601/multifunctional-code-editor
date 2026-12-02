#include "medit/LineList.hpp"

namespace medit {

LineList::~LineList() { clear(); }

LineList::LineList(LineList&& other) noexcept
    : head_(other.head_), tail_(other.tail_), count_(other.count_) {
    other.head_ = other.tail_ = nullptr;
    other.count_ = 0;
}

LineList& LineList::operator=(LineList&& other) noexcept {
    if (this != &other) {
        clear();
        head_ = other.head_;
        tail_ = other.tail_;
        count_ = other.count_;
        other.head_ = other.tail_ = nullptr;
        other.count_ = 0;
    }
    return *this;
}

LineNode* LineList::node(std::size_t index) const noexcept {
    if (index >= count_) return nullptr;

    // Walk from the nearer end: O(min(index, count_ - index)).
    if (index < count_ / 2) {
        LineNode* cur = head_;
        for (std::size_t i = 0; i < index; ++i) cur = cur->next;
        return cur;
    }
    LineNode* cur = tail_;
    for (std::size_t i = count_ - 1; i > index; --i) cur = cur->prev;
    return cur;
}

bool LineList::insert(std::size_t index, std::string text) {
    if (index > count_) return false;

    LineNode* fresh = new LineNode(std::move(text));

    if (count_ == 0) {                  // 1. empty list
        head_ = tail_ = fresh;
    } else if (index == 0) {            // 2. new head
        fresh->next = head_;
        head_->prev = fresh;
        head_ = fresh;
    } else if (index == count_) {       // 3. new tail, O(1) thanks to tail_
        fresh->prev = tail_;
        tail_->next = fresh;
        tail_ = fresh;
    } else {                            // 4. middle: splice before current line `index`
        LineNode* at = node(index);
        fresh->next = at;
        fresh->prev = at->prev;
        at->prev->next = fresh;
        at->prev = fresh;
    }
    ++count_;
    return true;
}

void LineList::pushBack(std::string text) { insert(count_, std::move(text)); }

bool LineList::erase(std::size_t index, std::string* removed) {
    LineNode* victim = node(index);
    if (!victim) return false;

    // Copy/move the text out *before* freeing the node.
    if (removed) *removed = std::move(victim->text);

    if (victim->prev) victim->prev->next = victim->next;
    else              head_ = victim->next;
    if (victim->next) victim->next->prev = victim->prev;
    else              tail_ = victim->prev;

    delete victim;
    --count_;
    return true;
}

void LineList::clear() noexcept {
    LineNode* cur = head_;
    while (cur) {
        LineNode* next = cur->next;
        delete cur;
        cur = next;
    }
    head_ = tail_ = nullptr;
    count_ = 0;
}

}  // namespace medit
