#include "medit/History.hpp"

namespace medit {

constexpr std::size_t History::kDefaultCapacity;

const char* toString(ActionType type) noexcept {
    switch (type) {
        case ActionType::Insert:  return "insert";
        case ActionType::Delete:  return "delete";
        case ActionType::Replace: return "replace";
    }
    return "unknown";
}

}  // namespace medit
