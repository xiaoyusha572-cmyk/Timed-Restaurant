#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_MOTION_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_MOTION_H_

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Map/KitchenMap.h"
#include "Player/DualInput.h"

namespace kitchen {
// Position is the center of a marker, measured in design-space points.
struct PlayerPosition {
  float x;
  float y;
};

// Advances one player inside the review area's center-coordinate bounds.
// Direction comes from DualInput (each component is -1, 0, or 1).
inline PlayerPosition AdvancePlayer(PlayerPosition position,
                                    Direction direction, float seconds,
                                    PlayerPosition minimum,
                                    PlayerPosition maximum) {
  constexpr float kSpeed = 80.0f;
  if (!(seconds > 0) || !std::isfinite(seconds)) return position;
  const float length =
      std::sqrt(direction.x * direction.x + direction.y * direction.y);
  if (length == 0) return position;
  const float step = kSpeed * seconds / length;
  return {
      std::max(minimum.x, std::min(maximum.x, position.x + direction.x * step)),
      std::max(minimum.y,
               std::min(maximum.y, position.y + direction.y * step))};
}
// Map-local coordinates, with the origin at the bottom left of tile (0, 0).
constexpr int kTileSize = 40;
constexpr int kFootRadius = 10;

inline PlayerPosition StationCenter(Cell cell) {
  return {(cell.x + 0.5f) * kTileSize, (cell.y + 0.5f) * kTileSize};
}

inline int FirstFootCell(float center) {
  return static_cast<int>(std::floor((center - kFootRadius) / kTileSize));
}
inline int LastFootCell(float center) {
  return static_cast<int>(std::ceil((center + kFootRadius) / kTileSize)) - 1;
}

// Scan each crossed tile edge, including on long frames. Contact is allowed;
// entering a solid tile is not. Both movement and station relocation use the
// same half-open footprint.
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

// Resolve both players from the same snapshot. Only inward movement is
// limited, so a stationary chef cannot be pushed and either chef can retreat.
inline void LimitApproach(float a, float b, float across, float& next_a,
                          float& next_b) {
  // Only the bodies collide. Hats, direction arrows and wall clearance
  // do not affect passing. Project the contact circle onto the swept axis.
  constexpr float kBodyDiameter = 16.0f;
  if (std::abs(across) >= kBodyDiameter) return;
  if (a > b) {
    LimitApproach(b, a, across, next_b, next_a);
    return;
  }
  const float spacing = std::min(
      b - a, std::sqrt(kBodyDiameter * kBodyDiameter - across * across));
  if (next_b - next_a >= spacing) return;
  if (next_a <= a) {
    next_b = next_a + spacing;
  } else if (next_b >= b) {
    next_a = next_b - spacing;
  } else {
    const float share = (next_a - a) / ((next_a - a) + (b - next_b));
    next_a = a + (b - a - spacing) * share;
    next_b = next_a + spacing;
  }
}

// Match the map sweep order so a long frame cannot swap the two players.
inline std::array<PlayerPosition, 2> MovePair(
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
  LimitApproach(from[0].x, from[1].x, from[0].y - from[1].y,
                next[0].x, next[1].x);
  for (unsigned i = 0; i < next.size(); ++i) {
    next[i].y = SweepAxis(map, false, from[i].y, next[i].y, next[i].x);
  }
  LimitApproach(from[0].y, from[1].y, next[0].x - next[1].x,
                next[0].y, next[1].y);
  return next;
}

inline std::vector<Cell> PlayerFootprint(PlayerPosition position) {
  std::vector<Cell> cells;
  for (int y = FirstFootCell(position.y); y <= LastFootCell(position.y); ++y)
    for (int x = FirstFootCell(position.x); x <= LastFootCell(position.x); ++x)
      cells.push_back({x, y});
  return cells;
}
// Prefer the center lane, then check lanes touched by the feet.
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

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_MOTION_H_
