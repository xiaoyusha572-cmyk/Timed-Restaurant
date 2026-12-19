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

constexpr int kSecondPlatingId = 12;

// A/B are player spawns. Multi-digit station IDs occupy one cell too.
inline int LayoutStationId(char marker) {
  if (marker == 'P') return kSecondPlatingId;
  if (marker == 'S') return 10;
  if (marker == 'C') return 11;
  return marker >= '1' && marker <= '9' ? marker - '0' : 0;
}

inline const char* SupplyName(int id) {
  switch (id) {
    case 1: return "排骨";
    case 2: return "茄子";
    case 3: return "贝贝南瓜";
    case 5: return "皮蛋";
    case 11: return "黄瓜";
    default: return "";
  }
}

inline bool IsSupplyMarker(char marker) {
  return marker == '1' || marker == '2' || marker == '3' ||
         marker == '5' || marker == 'C';
}

inline std::unique_ptr<KitchenMap> BuildLayout(const ReviewLayout& rows) {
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
      } else if (symbol == '.' || symbol == '#' || symbol == 'T') {
        tiles.push_back(symbol == '#' ? -1 : 0);
      } else {
        // 老地图可以没有蒸锅和垃圾桶。放了就和其他工位一样检查能不能走到。
        if (symbol == '4' || symbol == '8' || symbol == '5' ||
            symbol == 'C' || symbol == 'P')
          stations += symbol;
        if (stations.find(symbol) == std::string::npos) return nullptr;
        tiles.push_back(LayoutStationId(symbol));
      }
    }
  }
  if (!spawned[0] || !spawned[1]) return nullptr;
  auto map =
      KitchenMap::Create(kReviewWidth, kReviewHeight, std::move(tiles), spawns);
  if (!map) return nullptr;

  // Every station needs a reachable orthogonal approach from each spawn.
  // Orthogonal movement is undirected. Spawns in the same component
  // have identical approaches. A disconnected spawn must still be checked.
  std::array<bool, kReviewWidth * kReviewHeight> visited{};
  std::array<Cell, kReviewWidth * kReviewHeight> frontier;
  for (Cell spawn : spawns) {
    if (visited[spawn.y * kReviewWidth + spawn.x]) continue;
    std::array<bool, kSecondPlatingId + 1> reachable{};
    // Mark on enqueue: at most one entry per cell.
    std::size_t tail = 0;
    frontier[tail++] = spawn;
    visited[spawn.y * kReviewWidth + spawn.x] = true;
    constexpr Cell kOffsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (std::size_t i = 0; i < tail; ++i) {
      const Cell cell = frontier[i];
      for (Cell offset : kOffsets) {
        const Cell next{cell.x + offset.x, cell.y + offset.y};
        if (!map->Contains(next)) continue;
        const int station = map->StationAt(next);
        if (station) reachable[station] = true;
        const int index = next.y * kReviewWidth + next.x;
        if (map->Walkable(next) && !visited[index]) {
          visited[index] = true;
          frontier[tail++] = next;
        }
      }
    }
    for (char symbol : stations) {
      if (!reachable[LayoutStationId(symbol)]) return nullptr;
    }
  }
  return map;
}

inline Cell FindMarker(const ReviewLayout& rows, char marker) {
  for (int i = 0; i < kReviewHeight; ++i) {
    const auto x = rows[i].find(marker);
    if (x != std::string::npos)
      return {static_cast<int>(x), kReviewHeight - 1 - i};
  }
  return {-1, -1};
}

inline std::unique_ptr<KitchenMap> LoadReviewLayout(const ReviewLayout& rows) {
  auto map = BuildLayout(rows);
  if (!map) return nullptr;
  const Cell target = FindMarker(rows, 'T');
  if (!map->Contains(target)) return map;
  if (FindMarker(rows, '8').x < 0) return nullptr;
  // T is walkable. Validate both arrangements before accepting the draft.
  auto alternate = rows;
  const Cell stove = FindMarker(rows, '7');
  alternate[kReviewHeight - 1 - target.y][target.x] = '7';
  if (FindMarker(alternate, 'T').x >= 0) return nullptr;
  alternate[kReviewHeight - 1 - stove.y][stove.x] = '.';
  if (!BuildLayout(alternate)) return nullptr;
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
       {{"5.3.P4..9.S.", "............", ".6..####....", "....####..7.",
         "..A......B..", ".2.C8..T.1.."}}},
      {"corridors",
       "Offset Passage",
       {{"2.3.5#.4.9.S", ".....#......", ".6...#....7.", "..A.....B...",
         ".....#......", "C.8.P#..1.T."}}},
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
