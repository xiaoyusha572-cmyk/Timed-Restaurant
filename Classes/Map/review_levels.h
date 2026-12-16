#ifndef TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVELS_H_
#define TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVELS_H_

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Map/KitchenMap.h"

namespace kitchen {
constexpr int kReviewWidth = 12;
constexpr int kReviewHeight = 6;
using ReviewLayout = std::array<std::string, kReviewHeight>;

// Rows are written top-down. A/B are spawn cells and S is station 10.
inline std::unique_ptr<KitchenMap> LoadReviewLayout(const ReviewLayout& rows) {
  std::string stations = "123679S";
  std::array<Cell, 2> spawns{};
  std::array<bool, 2> spawned{};
  std::vector<int> tiles;
  tiles.reserve(kReviewWidth * kReviewHeight);
  for (int y = 0; y < kReviewHeight; ++y) {
    const auto& row = rows[kReviewHeight - 1 - y];
    if (row.size() != kReviewWidth) return nullptr;
    for (int x = 0; x < kReviewWidth; ++x) {
      const char symbol = row[x];
      if (symbol == 'A' || symbol == 'B') {
        const int player = symbol - 'A';
        if (spawned[player]) return nullptr;
        spawned[player] = true;
        spawns[player] = {x, y};
        tiles.push_back(0);
      } else if (symbol == '.' || symbol == '#') {
        tiles.push_back(symbol == '#' ? -1 : 0);
      } else {
        // 老地图可以没有蒸锅和垃圾桶。放了就和其他工位一样检查能不能走到。
        if (symbol == '4' || symbol == '8') stations += symbol;
        if (stations.find(symbol) == std::string::npos) return nullptr;
        tiles.push_back(symbol == 'S' ? 10 : symbol - '0');
      }
    }
  }
  if (!spawned[0] || !spawned[1]) return nullptr;
  auto map =
      KitchenMap::Create(kReviewWidth, kReviewHeight, std::move(tiles), spawns);
  if (!map) return nullptr;

  // Every station needs a reachable orthogonal approach from each spawn.
  for (Cell spawn : spawns) {
    std::array<bool, kReviewWidth * kReviewHeight> visited{};
    std::array<bool, 11> reachable{};
    std::vector<Cell> frontier{spawn};
    visited[spawn.y * kReviewWidth + spawn.x] = true;
    constexpr Cell kOffsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (std::size_t i = 0; i < frontier.size(); ++i) {
      const Cell cell = frontier[i];
      for (Cell offset : kOffsets) {
        const Cell next{cell.x + offset.x, cell.y + offset.y};
        if (!map->Contains(next)) continue;
        const int station = map->StationAt(next);
        if (station) reachable[station] = true;
        const int index = next.y * kReviewWidth + next.x;
        if (map->Walkable(next) && !visited[index]) {
          visited[index] = true;
          frontier.push_back(next);
        }
      }
    }
    for (char symbol : stations) {
      if (!reachable[symbol == 'S' ? 10 : symbol - '0']) return nullptr;
    }
  }
  return map;
}

struct ReviewLevel {
  const char* id;
  const char* name;
  ReviewLayout layout;
};

inline const std::array<ReviewLevel, 2>& ReviewLevels() {
  static const std::array<ReviewLevel, 2> levels{{
      {"island",
       "Central Island",
       {{"..3.....9.S.", "............", ".6..####....", "....####..7.",
         "..A......B..", ".2.......1.."}}},
      {"corridors",
       "Offset Passage",
       {{"2.3..#...9.S", ".....#......", ".6...#....7.", "..A.....B...",
         ".....#......", ".....#..1..."}}},
  }};
  return levels;
}

inline std::unique_ptr<KitchenMap> LoadReviewLevel(const std::string& id) {
  for (const auto& level : ReviewLevels()) {
    if (level.id == id) return LoadReviewLayout(level.layout);
  }
  return nullptr;
}
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVELS_H_
