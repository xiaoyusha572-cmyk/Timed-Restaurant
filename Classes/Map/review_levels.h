#ifndef TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVELS_H_
#define TIMED_RESTAURANT_CLASSES_MAP_REVIEW_LEVELS_H_

#include <array>
#include <bitset>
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

// Row-major, bottom-left origin, matching KitchenMap coordinates.
using SpawnCells = std::bitset<kReviewWidth * kReviewHeight>;

inline int SpawnIndex(Cell cell) {
  return cell.y * kReviewWidth + cell.x;
}

namespace layout_detail {
// Analyze geometry separately from spawn validity: an editor must be able
// to repair a spawn that is stranded in an otherwise legal draft.
inline std::unique_ptr<KitchenMap> Analyze(const ReviewLayout& rows,
                                           SpawnCells& eligible) {
  eligible.reset();
  std::bitset<kSecondPlatingId + 1> required;
  for (char symbol : std::string("123679S")) required.set(LayoutStationId(symbol));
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
        const int id = LayoutStationId(symbol);
        if (!id) return nullptr;
        required.set(id);
        tiles.push_back(id);
      }
    }
  }
  if (!spawned[0] || !spawned[1]) return nullptr;
  auto map =
      KitchenMap::Create(kReviewWidth, kReviewHeight, std::move(tiles), spawns);
  if (!map) return nullptr;

  // A component shares one set of reachable stations. Reuse the BFS
  // queue as its member list, including components with no current spawn.
  SpawnCells visited;
  std::array<Cell, kReviewWidth * kReviewHeight> frontier;
  for (int start = 0; start < kReviewWidth * kReviewHeight; ++start) {
    const Cell seed{start % kReviewWidth, start / kReviewWidth};
    if (visited[start] || !map->Walkable(seed)) continue;
    std::bitset<kSecondPlatingId + 1> reachable;
    // Mark on enqueue: at most one entry per cell.
    std::size_t tail = 0;
    frontier[tail++] = seed;
    visited.set(start);
    constexpr Cell kOffsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (std::size_t i = 0; i < tail; ++i) {
      const Cell cell = frontier[i];
      for (Cell offset : kOffsets) {
        const Cell next{cell.x + offset.x, cell.y + offset.y};
        if (!map->Contains(next)) continue;
        const int station = map->StationAt(next);
        if (station) reachable[station] = true;
        const int index = SpawnIndex(next);
        if (map->Walkable(next) && !visited[index]) {
          visited[index] = true;
          frontier[tail++] = next;
        }
      }
    }
    if (reachable == required) {
      for (std::size_t i = 0; i < tail; ++i)
        eligible.set(SpawnIndex(frontier[i]));
    }
  }
  return map;
}

inline bool BothEligible(const KitchenMap& map, const SpawnCells& cells) {
  return cells[SpawnIndex(map.Spawn(0))] && cells[SpawnIndex(map.Spawn(1))];
}
}  // namespace layout_detail

inline std::unique_ptr<KitchenMap> BuildLayout(const ReviewLayout& rows) {
  SpawnCells cells;
  auto map = layout_detail::Analyze(rows, cells);
  if (!map || !layout_detail::BothEligible(*map, cells)) return nullptr;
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

namespace layout_detail {
inline std::unique_ptr<KitchenMap> AnalyzeRoute(const ReviewLayout& rows,
                                                SpawnCells& cells) {
  auto map = Analyze(rows, cells);
  if (!map) return nullptr;
  const Cell target = FindMarker(rows, 'T');
  if (!map->Contains(target)) return map;
  if (FindMarker(rows, '8').x < 0) return nullptr;
  // T is walkable. Validate both arrangements before accepting the draft.
  auto alternate = rows;
  const Cell stove = FindMarker(rows, '7');
  if (!map->Contains(stove)) return nullptr;
  alternate[kReviewHeight - 1 - target.y][target.x] = '7';
  if (FindMarker(alternate, 'T').x >= 0) return nullptr;
  alternate[kReviewHeight - 1 - stove.y][stove.x] = '.';
  SpawnCells moved;
  if (!Analyze(alternate, moved)) return nullptr;
  cells &= moved;
  return map;
}
}  // namespace layout_detail

inline std::unique_ptr<KitchenMap> LoadReviewLayout(const ReviewLayout& rows) {
  SpawnCells cells;
  auto map = layout_detail::AnalyzeRoute(rows, cells);
  if (!map || !layout_detail::BothEligible(*map, cells)) return nullptr;
  return map;
}

// Moving one spawn never changes walkability. The other must remain legal.
inline SpawnCells SpawnDestinations(const ReviewLayout& rows, char marker) {
  SpawnCells cells;
  const auto map = layout_detail::AnalyzeRoute(rows, cells);
  if (!map || (marker != 'A' && marker != 'B') ||
      !cells[SpawnIndex(map->Spawn(marker == 'A' ? 1 : 0))]) return {};
  return cells;
}

struct ReviewLevel {
  const char* id;
  const char* name;
  ReviewLayout layout;
  bool solo = false;  // 只决定这局的玩法，不写进地图存档。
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
