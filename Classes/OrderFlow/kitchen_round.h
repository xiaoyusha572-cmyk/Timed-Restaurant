#ifndef TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_
#define TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_

#include "FoodStation/food_station.h"
#include "OrderFlow/order_flow.h"

namespace kitchen {

// 联调场景用同一局状态来推进订单和工位。
class KitchenRound {
 public:
  bool Start(const RoundConfig& config, ScoringMode mode = ScoringMode::Standard) {
    if (!flow_.Start(config, mode)) return false;
    stations_.Reset();
    return true;
  }

  double Advance(double elapsed_seconds) {
    const double effective_seconds = flow_.Advance(elapsed_seconds);
    stations_.Advance(effective_seconds);
    return effective_seconds;
  }

  DeliveryResult SubmitHeldPlate(unsigned player_index, ItemId item_id) {
    if (flow_.Status() != RoundStatus::Running) {
      return {DeliveryStatus::RoundInactive, 0, 0, 0};
    }
    const Plate* plate = stations_.GetPlate(item_id);
    if (!plate) return {DeliveryStatus::PlateUnavailable, 0, 0, 0};

    // 先核对菜和订单，匹配成功才由 B 收走该玩家手里的餐盘。
    return flow_.SubmitPlate(*plate, [this, player_index, item_id]() {
      return stations_.ConsumeServedPlate(player_index, item_id);
    });
  }

  void TogglePause() {
    if (!flow_.Pause()) flow_.Resume();
  }

  bool Restart() {
    if (!flow_.Restart()) return false;
    stations_.Reset();
    return true;
  }

  RoundStatus Status() const { return flow_.Status(); }
  HudSnapshot GetHud() const { return flow_.GetHud(); }
  FoodStations& Stations() { return stations_; }

 private:
  OrderFlow flow_;
  FoodStations stations_;
};

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_
