#ifndef TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_
#define TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_

#include <istream>
#include <ostream>
#include <string>
#include <utility>

#include "Map/review_levels.h"

namespace kitchen {
// Drafts may temporarily block paths. Build and Save require a playable map.
class ReviewLevelEditor {
 public:
  explicit ReviewLevelEditor(const ReviewLevel& level)
      : layout_(level.layout) {}

  const ReviewLayout& Layout() const { return layout_; }

  // 每种新工位只放一个。点回原格可以撤掉，换位置用移动工具。
  bool ToggleExtraStation(Cell cell, char station) {
    if (!Contains(cell) || (station != '4' && station != '8')) return false;
    char& tile = At(cell);
    if (tile == station) {
      tile = '.';
      return true;
    }
    if (tile != '.') return false;
    for (const auto& row : layout_) {
      if (row.find(station) != std::string::npos) return false;
    }
    tile = station;
    return true;
  }

  bool SetWall(Cell cell, bool wall) {
    if (!Contains(cell)) return false;
    char& tile = At(cell);
    if (tile != '.' && tile != '#') return false;
    tile = wall ? '#' : '.';
    return true;
  }

  // Moves a station or spawn to open floor, preserving its identity.
  bool MoveMarker(Cell from, Cell to) {
    if (!Contains(from) || !Contains(to)) return false;
    char& source = At(from);
    char& target = At(to);
    if (source == '.' || source == '#' || target != '.') return false;
    target = source;
    source = '.';
    return true;
  }

  std::unique_ptr<KitchenMap> Build() const {
    return LoadReviewLayout(layout_);
  }

  bool Save(std::ostream& output) const {
    if (!Build()) return false;
    output << "KITCHEN_LAYOUT 1\n";
    for (const auto& row : layout_) output << row << '\n';
    return static_cast<bool>(output);
  }

  // Read into a temporary layout so a failed import preserves the draft.
  bool Load(std::istream& input) {
    std::string line;
    if (!ReadLine(input, &line) || line != "KITCHEN_LAYOUT 1") return false;
    ReviewLayout candidate;
    for (auto& row : candidate) {
      if (!ReadLine(input, &row)) return false;
    }
    if (!LoadReviewLayout(candidate)) return false;
    input >> std::ws;
    if (input.bad() || !input.eof()) return false;
    layout_ = std::move(candidate);
    return true;
  }

 private:
  static bool ReadLine(std::istream& input, std::string* line) {
    if (!std::getline(input, *line)) return false;
    if (!line->empty() && line->back() == '\r') line->pop_back();
    return true;
  }

  static bool Contains(Cell cell) {
    return cell.x >= 0 && cell.x < kReviewWidth && cell.y >= 0 &&
           cell.y < kReviewHeight;
  }

  char& At(Cell cell) { return layout_[kReviewHeight - 1 - cell.y][cell.x]; }

  ReviewLayout layout_;
};
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_
