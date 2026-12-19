#ifndef TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_
#define TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_

#include "FoodStation/food_station.h"
#include "OrderFlow/order_flow.h"

namespace kitchen {

inline RoundConfig KitchenOrders(bool has_steamer) {
  RoundConfig config{
      150.0, 75,
      {{"grilled-meat", 70.0}, {"roasted-tomato", 95.0},
       {"garden-salad", 100.0}},
      {{35.0, {"grilled-meat", 65.0}},
       {55.0, {"roasted-tomato", 75.0}},
       {75.0, {"garden-salad", 70.0}}}};
  // 旧存档里没有蒸锅，别给玩家发做不了的订单。
  if (has_steamer) {
    config.orders.push_back({"steamed-tomato", 85.0});
    config.scheduledOrders.push_back({100.0, {"steamed-tomato", 50.0}});
  }
  return config;
}

// 联调场景用同一局状态来推进订单和工位。
class KitchenRound {
 public:
  bool Start(const RoundConfig& config, ScoringMode mode = ScoringMode::Standard) {
    if (!flow_.Start(config, mode)) return false;
    stations_.Reset();
    return true;
  }

  double Advance(double elapsed_seconds) {
    // 蒸锅和移位都在工位里计时，每帧只传一次实际走过的秒数。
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
