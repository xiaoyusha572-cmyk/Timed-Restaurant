#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Map/KitchenMap.h"
#include "Player/DualInput.h"

namespace kitchen {
// 厨师在地图上的中心坐标
struct PlayerPosition {
  float x;
  float y;
};

constexpr float kWalkSpeed = 80.f;

// 单人移动的方向和距离
inline PlayerPosition AdvancePlayer(PlayerPosition position,
                                    Direction direction, float seconds,
                                    PlayerPosition minimum,
                                    PlayerPosition maximum) {
  if (!(seconds > 0) || !std::isfinite(seconds)) return position;
  // 先把方向向量的长度算出来，避免斜走比直走快
  const float length =
      std::sqrt(direction.x * direction.x + direction.y * direction.y);
  if (length == 0) return position;
  const float step = kWalkSpeed * seconds / length;
  return {
      std::max(minimum.x, std::min(maximum.x, position.x + direction.x * step)),
      std::max(minimum.y,
               std::min(maximum.y, position.y + direction.y * step))};
}
// 地图左下角是坐标原点
constexpr int kTileSize = 40;
constexpr int kFootRadius = 10;

inline PlayerPosition StationCenter(Cell cell) {
  return {(cell.x + 0.5f) * kTileSize, (cell.y + 0.5f) * kTileSize};
}

inline int FirstFootCell(float center) {
  return static_cast<int>(std::floor((center - kFootRadius) / kTileSize));
}
// 脚刚好贴着格子边缘时，不算踩进下一格
inline int LastFootCell(float center) {
  return static_cast<int>(std::ceil((center + kFootRadius) / kTileSize)) - 1;
}

// 沿移动方向逐格检查，防止掉帧时穿过墙或工位
inline float SweepAxis(const KitchenMap& map, bool horizontal, float from,
                       float to, float across) {
  if (from == to) return from;
  const int step = to > from ? 1 : -1;
  const int first = step > 0 ? LastFootCell(from) : FirstFootCell(from);
  const int last = step > 0 ? LastFootCell(to) : FirstFootCell(to);
  for (int cell = first; cell != last;) {
    cell += step;
    for (int side = FirstFootCell(across); side <= LastFootCell(across);
         ++side) {
      if (!map.Walkable(horizontal ? Cell{cell, side} : Cell{side, cell})) {
        return step > 0 ? cell * kTileSize - kFootRadius
                        : (cell + 1) * kTileSize + kFootRadius;
      }
    }
  }
  return to;
}

// 先走横向再走纵向，碰到墙后还能沿墙移动
inline PlayerPosition MoveOnMap(const KitchenMap& map, PlayerPosition from,
                                Direction direction, float seconds) {
  auto to = AdvancePlayer(
      from, direction, seconds, {kFootRadius, kFootRadius},
      {map.Width() * static_cast<float>(kTileSize) - kFootRadius,
       map.Height() * static_cast<float>(kTileSize) - kFootRadius});
  to.x = SweepAxis(map, true, from.x, to.x, from.y);
  to.y = SweepAxis(map, false, from.y, to.y, to.x);
  return to;
}

// 两人的相对位置落在竖直胶囊边界时刚好接触，方向箭头不参与碰撞。
// 端部半径为 kChefGapX，中间直段的半长为 kChefGapY 减去该半径。
constexpr float kChefGapX = 21.f;
constexpr float kChefGapY = 39.f;
constexpr float kStraight = kChefGapY - kChefGapX;

inline float ChefCapOffset(float dy) {
  return std::max(0.f, std::abs(dy) - kStraight);
}

// 用圆弧算出两人侧身经过时要留出的距离
inline float ChefArc(float offset) {
  return std::sqrt(std::max(0.f, kChefGapX * kChefGapX - offset * offset));
}

// 只限制两人互相靠近的那段距离，不把站着的人推走
inline void LimitApproach(float a, float b, float gap, float& next_a,
                          float& next_b) {
  if (a > b) {
    LimitApproach(b, a, gap, next_b, next_a);
    return;
  }
  // 若起始间距已经偏小，只阻止继续靠近，避免强行分开时把玩家推入墙内。
  const float spacing = std::min(b - a, gap);
  if (next_b - next_a >= spacing) return;
  if (next_a <= a) {
    next_b = next_a + spacing;
  } else if (next_b >= b) {
    next_a = next_b - spacing;
  } else {
    // 两个人同时往前走时，按各自的步长分配剩下的空间
    const float share = (next_a - a) / ((next_a - a) + (b - next_b));
    next_a = a + (b - a - spacing) * share;
    next_b = next_a + spacing;
  }
}

// 先算完两人的横向移动，再一起处理纵向移动
inline std::array<PlayerPosition, 2> MovePairStep(
    const KitchenMap& map, const std::array<PlayerPosition, 2>& from,
    const std::array<Direction, 2>& directions, float seconds) {
  auto next = from;
  for (unsigned i = 0; i < next.size(); ++i) {
    next[i] = AdvancePlayer(from[i], directions[i], seconds,
                            {kFootRadius, kFootRadius},
                            {float(map.Width() * kTileSize - kFootRadius),
                             float(map.Height() * kTileSize - kFootRadius)});
    next[i].x = SweepAxis(map, true, from[i].x, next[i].x, from[i].y);
  }
  const float cap = ChefCapOffset(from[0].y - from[1].y);
  if (cap < kChefGapX)
    LimitApproach(from[0].x, from[1].x, ChefArc(cap), next[0].x, next[1].x);
  for (unsigned i = 0; i < next.size(); ++i) {
    next[i].y = SweepAxis(map, false, from[i].y, next[i].y, next[i].x);
  }
  const float dx = std::abs(next[0].x - next[1].x);
  if (dx < kChefGapX)
    LimitApproach(from[0].y, from[1].y, kStraight + ChefArc(dx),
                  next[0].y, next[1].y);
  return next;
}

// 一帧走得太远时拆成几小步，避免两人迎面穿过去
inline std::array<PlayerPosition, 2> MovePair(
    const KitchenMap& map, const std::array<PlayerPosition, 2>& from,
    const std::array<Direction, 2>& directions, float seconds) {
  if (!(seconds > 0) || !std::isfinite(seconds)) return from;
  // 每人的单步位移上限取 kChefGapX 的四分之一，以便检测交叉移动的中间位置。
  constexpr float kStepSeconds = kChefGapX / (4.f * kWalkSpeed);
  // 按地图大小限制步数，避免卡顿后一次计算太久
  const float limit = 2.f * (map.Width() + map.Height()) * kTileSize / kWalkSpeed;
  seconds = std::min(seconds, limit);
  const int count = static_cast<int>(std::ceil(seconds / kStepSeconds));
  auto next = from;
  for (int i = 0; i < count; ++i)
    next = MovePairStep(map, next, directions, seconds / count);
  return next;
}

// 厨师脚下覆盖的格子
inline std::vector<Cell> PlayerFootprint(PlayerPosition position) {
  std::vector<Cell> cells;
  for (int y = FirstFootCell(position.y); y <= LastFootCell(position.y); ++y)
    for (int x = FirstFootCell(position.x); x <= LastFootCell(position.x); ++x)
      cells.push_back({x, y});
  return cells;
}
// 高亮和交互共用此函数，返回玩家的站位格。
// 优先检查中心格正前方，跨格时只沿侧向调整站位，保持交互距离不变。
inline Cell InteractionCell(const KitchenMap& map, PlayerPosition position,
                            Facing facing) {
  const Cell center{static_cast<int>(position.x / kTileSize),
                    static_cast<int>(position.y / kTileSize)};
  if (map.StationInFront(center, facing)) return center;
  const bool horizontal = facing == Facing::Left || facing == Facing::Right;
  for (Cell foot : PlayerFootprint(position)) {
    const Cell lane =
        horizontal ? Cell{center.x, foot.y} : Cell{foot.x, center.y};
    if (map.StationInFront(lane, facing)) return lane;
  }
  return center;
}

}
