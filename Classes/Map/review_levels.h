#pragma once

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

// 两个出生点分别用 A 和 B 表示
// 两位数的工位编号也只占一个格子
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

// 从左下角开始逐行标记可用的出生点
using SpawnCells = std::bitset<kReviewWidth * kReviewHeight>;

inline int SpawnIndex(Cell cell) {
  return cell.y * kReviewWidth + cell.x;
}

namespace layout_detail {
// 先找出能走到各个工位的空地，再检查出生点
// 这样就能在编辑器里修复被困住的出生点
inline std::unique_ptr<KitchenMap> Analyze(const ReviewLayout& rows,
                                           SpawnCells& eligible) {
  eligible.reset();
  std::bitset<kSecondPlatingId + 1> required;
  for (char symbol : std::string("123679S")) required.set(LayoutStationId(symbol));
  std::array<Cell, 2> spawns{};
  std::array<bool, 2> spawned{};
  std::vector<int> tiles;
  tiles.reserve(kReviewWidth * kReviewHeight);
  // 把文件里的行号换成从下往上数的地图坐标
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

  // 用广度优先搜索找出互相连通的空地
  // 同一片空地能到达的工位相同，只需检查一遍
  SpawnCells visited;
  std::array<Cell, kReviewWidth * kReviewHeight> frontier;
  for (int start = 0; start < kReviewWidth * kReviewHeight; ++start) {
    const Cell seed{start % kReviewWidth, start / kReviewWidth};
    if (visited[start] || !map->Walkable(seed)) continue;
    std::bitset<kSecondPlatingId + 1> reachable;
    // 入队时标记，每格至多入队一次，因此按地图格数分配的队列不会溢出。
    std::size_t tail = 0;
    frontier[tail++] = seed;
    visited.set(start);
    constexpr Cell kOffsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (std::size_t i = 0; i < tail; ++i) {
      const Cell cell = frontier[i];
      for (Cell offset : kOffsets) {
        const Cell next{cell.x + offset.x, cell.y + offset.y};
        if (!map->Contains(next)) continue;
        // 从相邻空地可面向工位，因此只记录可接近的工位编号，不把工位格加入队列。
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
}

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
  // 备用炉位平时可以走人
  // 烤炉移过去以后也要保证通路畅通
  auto alternate = rows;
  const Cell stove = FindMarker(rows, '7');
  if (!map->Contains(stove)) return nullptr;
  alternate[kReviewHeight - 1 - target.y][target.x] = '7';
  if (FindMarker(alternate, 'T').x >= 0) return nullptr;
  alternate[kReviewHeight - 1 - stove.y][stove.x] = '.';
  SpawnCells moved;
  if (!Analyze(alternate, moved)) return nullptr;
  // 只保留移炉前后都能到达所有工位的出生点
  cells &= moved;
  return map;
}
}

inline std::unique_ptr<KitchenMap> LoadLayout(const ReviewLayout& rows) {
  SpawnCells cells;
  auto map = layout_detail::AnalyzeRoute(rows, cells);
  if (!map || !layout_detail::BothEligible(*map, cells)) return nullptr;
  return map;
}

// 移动一个出生点时，另一个出生点仍要能走到所有工位
inline SpawnCells SpawnSpots(const ReviewLayout& rows, char marker) {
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
  bool solo = false;  // 只影响本局人数，不写进地图存档
};

// 中央岛台和错位通道的初始布局
inline const std::array<ReviewLevel, 2>& Levels() {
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

// 按关卡编号查找地图
inline std::unique_ptr<KitchenMap> LoadLevel(const std::string& id) {
  for (const auto& level : Levels()) {
    if (level.id == id) return LoadLayout(level.layout);
  }
  return nullptr;
}
}
