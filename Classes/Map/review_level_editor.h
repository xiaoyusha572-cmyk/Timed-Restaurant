#ifndef TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_
#define TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_

#include <array>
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

  // 蒸锅可以增删，垃圾桶只能移动。
  bool ToggleSteamer(Cell cell) {
    if (!Contains(cell)) return false;
    char& tile = At(cell);
    if (tile == '4') {
      tile = '.';
      return true;
    }
    if (tile != '.' || FindMarker(layout_, '4').x >= 0) return false;
    tile = '4';
    return true;
  }

  // Add only missing supplies to legacy drafts, never overwrite a tile.
  bool AddSupply(Cell cell, char marker) {
    if ((marker != 'C' && marker != '5') || !Contains(cell) ||
        At(cell) != '.' || FindMarker(layout_, marker).x >= 0) return false;
    At(cell) = marker;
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

  // Indexed by map coordinates [y][x], starting at the bottom left.
  using Destinations = std::array<std::array<bool, kReviewWidth>, kReviewHeight>;

  Destinations PreviewMove(Cell from) const {
    Destinations result{};
    if (!Contains(from)) return result;
    // One-entry cache. Comparing the actual draft covers load, undo and
    // reset without scattering invalidation flags across editing methods.
    if (from == preview_source_ && layout_ == preview_layout_)
      return preview_result_;

    for (const auto& row : layout_) {
      if (row.size() != kReviewWidth) return result;
    }
    auto draft = layout_;
    char& source = draft[kReviewHeight - 1 - from.y][from.x];
    if (source == '.' || source == '#') return result;
    const bool spawn = source == 'A' || source == 'B';
    const auto cells = spawn ? SpawnDestinations(layout_, source) : SpawnCells{};
    for (int y = 0; y < kReviewHeight; ++y) {
      for (int x = 0; x < kReviewWidth; ++x) {
        char& target = draft[kReviewHeight - 1 - y][x];
        if (target != '.') continue;
        if (spawn) {
          result[y][x] = cells[SpawnIndex({x, y})];
          continue;
        }
        std::swap(source, target);
        result[y][x] = static_cast<bool>(LoadReviewLayout(draft));
        std::swap(source, target);
      }
    }
    preview_layout_ = layout_;
    preview_source_ = from;
    preview_result_ = result;
    return result;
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
      if (!ReadLine(input, &row) || row.size() != kReviewWidth) return false;
    }
    input >> std::ws;
    if (input.bad() || !input.eof()) return false;
    if (FindMarker(candidate, '8').x < 0 && !AddMissingBin(candidate)) return false;
    if (!LoadReviewLayout(candidate)) return false;
    layout_ = std::move(candidate);
    return true;
  }

 private:
  // 旧存档里没有垃圾桶时，找一格不堵路的空地。读档不会改写原文件。
  static bool AddMissingBin(ReviewLayout& rows) {
    for (auto& row : rows) {
      for (char& tile : row) {
        if (tile != '.') continue;
        tile = '8';
        if (LoadReviewLayout(rows)) return true;
        tile = '.';
      }
    }
    return false;
  }

  static bool ReadLine(std::istream& input, std::string* line) {
    if (!std::getline(input, *line)) return false;
    if (!line->empty() && line->back() == '\r') line->pop_back();
    return true;
  }

  // Validate the actual row before any unchecked access in At().
  bool Contains(Cell cell) const {
    return cell.x >= 0 && cell.x < kReviewWidth && cell.y >= 0 &&
           cell.y < kReviewHeight &&
           layout_[kReviewHeight - 1 - cell.y].size() == kReviewWidth;
  }

  char& At(Cell cell) { return layout_[kReviewHeight - 1 - cell.y][cell.x]; }

  ReviewLayout layout_;
  mutable Cell preview_source_{-1, -1};
  mutable ReviewLayout preview_layout_{};
  mutable Destinations preview_result_{};
};
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVEL_EDITOR_H_
