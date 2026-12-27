#pragma once

#include <array>
#include <istream>
#include <ostream>
#include <string>
#include <utility>

#include "Map/review_levels.h"

namespace kitchen {
// 草稿可以暂时堵住通道，保存和试玩前必须恢复通路
class LevelEditor {
 public:
  explicit LevelEditor(const ReviewLevel& level)
      : layout_(level.layout) {}

  const ReviewLayout& Layout() const { return layout_; }

  // 蒸锅可以增删，垃圾桶只能移动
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

  // 只给旧地图补上缺少的供应点，不覆盖已有工位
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

  // 移动工位或出生点时保留原来的标记
  bool MoveMarker(Cell from, Cell to) {
    if (!Contains(from) || !Contains(to)) return false;
    char& source = At(from);
    char& target = At(to);
    if (source == '.' || source == '#' || target != '.') return false;
    target = source;
    source = '.';
    return true;
  }

  // 预览结果从左下角开始，先按行再按列查找
  using Destinations = std::array<std::array<bool, kReviewWidth>, kReviewHeight>;

  Destinations PreviewMove(Cell from) const {
    Destinations result{};
    if (!Contains(from)) return result;
    // 选中的格子和草稿都没变时，直接沿用上次的预览
    if (from == preview_source_ && layout_ == preview_layout_)
      return preview_result_;

    for (const auto& row : layout_) {
      if (row.size() != kReviewWidth) return result;
    }
    auto draft = layout_;
    char& source = draft[kReviewHeight - 1 - from.y][from.x];
    if (source == '.' || source == '#') return result;
    // 移动出生点不会改变通路，可以一次找出所有可选位置
    const bool spawn = source == 'A' || source == 'B';
    const auto cells = spawn ? SpawnSpots(layout_, source) : SpawnCells{};
    for (int y = 0; y < kReviewHeight; ++y) {
      for (int x = 0; x < kReviewWidth; ++x) {
        char& target = draft[kReviewHeight - 1 - y][x];
        if (target != '.') continue;
        if (spawn) {
          result[y][x] = cells[SpawnIndex({x, y})];
          continue;
        }
        // 工位会挡路，所以每次试移后都要还原草稿
        std::swap(source, target);
        result[y][x] = static_cast<bool>(LoadLayout(draft));
        std::swap(source, target);
      }
    }
    preview_layout_ = layout_;
    preview_source_ = from;
    preview_result_ = result;
    return result;
  }

  std::unique_ptr<KitchenMap> Build() const {
    return LoadLayout(layout_);
  }

  // 通过地图校验后才写入存档
  bool Save(std::ostream& output) const {
    if (!Build()) return false;
    output << "KITCHEN_LAYOUT 1\n";
    for (const auto& row : layout_) output << row << '\n';
    return static_cast<bool>(output);
  }

  // 先把文件读进临时布局，读错时保留当前草稿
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
    if (!LoadLayout(candidate)) return false;
    layout_ = std::move(candidate);
    return true;
  }

 private:
  // 给缺少垃圾桶的旧地图找一格不挡路的空地
  static bool AddMissingBin(ReviewLayout& rows) {
    for (auto& row : rows) {
      for (char& tile : row) {
        if (tile != '.') continue;
        tile = '8';
        if (LoadLayout(rows)) return true;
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

  // 草稿可能缺列，访问格子前先检查这一行的实际长度
  bool Contains(Cell cell) const {
    return cell.x >= 0 && cell.x < kReviewWidth && cell.y >= 0 &&
           cell.y < kReviewHeight &&
           layout_[kReviewHeight - 1 - cell.y].size() == kReviewWidth;
  }

  char& At(Cell cell) { return layout_[kReviewHeight - 1 - cell.y][cell.x]; }

  ReviewLayout layout_;
  // 预览只更新缓存，不改变地图草稿，因此只有缓存成员需要 mutable。
  mutable Cell preview_source_{-1, -1};
  mutable ReviewLayout preview_layout_{};
  mutable Destinations preview_result_{};
};
}
