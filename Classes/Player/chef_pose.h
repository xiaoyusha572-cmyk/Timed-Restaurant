#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_CHEF_POSE_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_CHEF_POSE_H_

#include <cmath>

#include "Player/player_motion.h"

namespace kitchen {

// Use resolved travel so pushing against a wall doesn't animate the feet.
class WalkCycle {
 public:
  float Step(PlayerPosition before, PlayerPosition after) {
    const float distance = std::hypot(after.x - before.x, after.y - before.y);
    if (distance == 0) {
      travel_ = 0;
      return 0;
    }
    constexpr float kStride = 24;
    travel_ = std::fmod(travel_ + distance, kStride);
    return std::sin(travel_ * (6.2831853f / kStride));
  }

 private:
  float travel_ = 0;
};

inline Cell FacingOffset(Facing facing) {
  switch (facing) {
    case Facing::Left:
      return {-1, 0};
    case Facing::Right:
      return {1, 0};
    case Facing::Up:
      return {0, 1};
    case Facing::Down:
      return {0, -1};
  }
  return {0, 0};
}

// A target means the request can be sent, even if the station is busy.
inline Cell HighlightCell(const KitchenMap& map, PlayerPosition position,
                          Facing facing) {
  const Cell lane = InteractionCell(map, position, facing);
  if (!map.StationInFront(lane, facing)) return {-1, -1};
  const Cell offset = FacingOffset(facing);
  return {lane.x + offset.x, lane.y + offset.y};
}

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_CHEF_POSE_H_
