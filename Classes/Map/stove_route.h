#ifndef TIMED_RESTAURANT_CLASSES_MAP_STOVE_ROUTE_H_
#define TIMED_RESTAURANT_CLASSES_MAP_STOVE_ROUTE_H_

#include <algorithm>
#include <array>
#include <utility>

#include "FoodStation/food_station.h"
#include "Map/review_levels.h"
#include "Player/player_motion.h"

namespace kitchen {

constexpr double kStoveInterval = 12.0;

// Display only. FoodStations owns permission to move and the retry state.
class StoveCue {
 public:
  enum class State { Hidden, Soon, Blocked };
  State Advance(double effective, bool moved, RelocationStage stage) {
    if (moved || stage == RelocationStage::Fixed) {
      remaining_ = kStoveInterval;
      return State::Hidden;
    }
    remaining_ = std::max(0.0, remaining_ - effective);
    if (stage == RelocationStage::Due) return State::Blocked;
    return remaining_ <= 2.0 ? State::Soon : State::Hidden;
  }

 private:
  double remaining_ = kStoveInterval;
};

// The layout owns both endpoints. Only swap them after the map accepts a move.
inline bool UpdateStove(FoodStations& food, KitchenMap& map, ReviewLayout& rows,
                        const std::array<PlayerPosition, 2>& players) {
  StationSnapshot state{};
  if (!food.ReadStation(7, state) || state.relocation != RelocationStage::Due)
    return false;
  const Cell target = FindMarker(rows, 'T');
  const Cell source = FindMarker(rows, '7');
  if (!map.Contains(target) || map.StationAt(source) != 7) return false;
  auto feet = PlayerFootprint(players[0]);
  const auto other = PlayerFootprint(players[1]);
  feet.insert(feet.end(), other.begin(), other.end());
  if (!food.BeginRelocation(7)) return false;
  const bool moved = map.MoveStation(7, target, feet) == MoveResult::Ok;
  food.FinishRelocation(7, moved);
  if (moved) {
    std::swap(rows[kReviewHeight - 1 - source.y][source.x],
              rows[kReviewHeight - 1 - target.y][target.x]);
  }
  return moved;
}

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_STOVE_ROUTE_H_
