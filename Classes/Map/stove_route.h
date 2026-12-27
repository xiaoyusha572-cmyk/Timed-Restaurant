#pragma once

#include <algorithm>
#include <array>
#include <utility>

#include "FoodStation/food_station.h"
#include "Map/review_levels.h"
#include "Player/player_motion.h"

namespace kitchen {

constexpr double kStoveInterval = 12.0;

// 移炉提示只负责显示，移动时机由工位决定
class StoveCue {
 public:
  enum class State { Hidden, Soon, Blocked };
  State Advance(double effective, bool moved, RelocationStage stage) {
    if (moved || stage == RelocationStage::Fixed) {
      remaining_ = kStoveInterval;
      return State::Hidden;
    }
    remaining_ = std::max(0.0, remaining_ - effective);
    // 到点还没移走时显示受阻提示
    if (stage == RelocationStage::Due) return State::Blocked;
    return remaining_ <= 2.0 ? State::Soon : State::Hidden;
  }

 private:
  double remaining_ = kStoveInterval;
};

// 在烤炉和备用炉位之间切换
inline bool UpdateStove(FoodStations& food, KitchenMap& map, ReviewLayout& rows,
                        const std::array<PlayerPosition, 2>& players) {
  StationSnapshot state{};
  if (!food.ReadStation(7, state) || state.relocation != RelocationStage::Due)
    return false;
  const Cell target = FindMarker(rows, 'T');
  const Cell source = FindMarker(rows, '7');
  if (!map.Contains(target) || map.StationAt(source) != 7) return false;
  // 两名厨师脚下的格子都不能用来放烤炉
  auto feet = PlayerFootprint(players[0]);
  const auto other = PlayerFootprint(players[1]);
  feet.insert(feet.end(), other.begin(), other.end());
  if (!food.BeginRelocation(7)) return false;
  const bool moved = map.MoveStation(7, target, feet) == MoveResult::Ok;
  // 即使玩家挡住目标格，也要把失败结果回传给工位，结束本次移位尝试。
  food.FinishRelocation(7, moved);
  // 只交换布局中的位置标记。烤炉编号不变，炉内食物和加工记录仍属于同一工位。
  if (moved) {
    std::swap(rows[kReviewHeight - 1 - source.y][source.x],
              rows[kReviewHeight - 1 - target.y][target.x]);
  }
  return moved;
}

}
