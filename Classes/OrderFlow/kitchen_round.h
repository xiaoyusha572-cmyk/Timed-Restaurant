#ifndef TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_
#define TIMED_RESTAURANT_CLASSES_ORDER_FLOW_KITCHEN_ROUND_H_

#include "FoodStation/food_station.h"
#include "Map/review_levels.h"
#include "OrderFlow/order_flow.h"

namespace kitchen {

inline bool CanCook(const ReviewLayout& rows, const Recipe& recipe) {
  auto has = [&](char tile) { return FindMarker(rows, tile).x >= 0; };
  if (!has('9') || !has('S')) return false;
  for (const auto& part : recipe.ingredients) {
    char source;
    switch (part.ingredient) {
      case Ingredient::Ribs: source = '1'; break;
      case Ingredient::Eggplant: source = '2'; break;
      case Ingredient::Kabocha: source = '3'; break;
      case Ingredient::CenturyEgg: source = '5'; break;
      case Ingredient::Cucumber: source = 'C'; break;
      default: return false;
    }
    if (!has(source)) return false;
    for (Step step : part.steps) {
      if (!has(step == Step::Chop ? '6' : step == Step::Heat ? '7' : '4')) return false;
    }
  }
  return true;
}

inline RoundConfig KitchenOrders(const ReviewLevel& level) {
  RoundConfig config{150.0, 75, {}, {}};
  const bool night = std::string(level.id) == "corridors";
  auto offer = [&](double at, const char* id, double seconds) {
    const auto* recipe = FindRecipe(id);
    if (!recipe || !CanCook(level.layout, *recipe)) return;
    if (at == 0) config.orders.push_back({id, seconds});
    else config.scheduledOrders.push_back({at, {id, seconds}});
  };
  // 两道蒸菜的时段错开，双蒸菜至少保留两轮蒸制和往返时间。
  // 通道先交两份双食材菜时，给首张烤排骨留出跨区取送时间。
  offer(0, "honey-ribs", night ? 85 : 65);
  offer(0, night ? "century-cucumber" : "garlic-eggplant", 70);
  offer(0, night ? "eggplant-ribs" : "steamed-kabocha", night ? 85 : 70);
  offer(20, night ? "garlic-eggplant" : "century-cucumber", night ? 85 : 65);
  offer(40, "honey-ribs", night ? 78 : 55);
  offer(night ? 86 : 72, night ? "steamed-kabocha" : "eggplant-ribs", night ? 60 : 75);
  offer(90, night ? "century-cucumber" : "garlic-eggplant", 55);
  offer(115, "honey-ribs", 35);
  if (config.orders.empty() && !config.scheduledOrders.empty()) {
    config.orders.push_back(config.scheduledOrders.front().order);
    config.scheduledOrders.erase(config.scheduledOrders.begin());
  }
  return config;
}

// 联调场景用同一局状态来推进订单和工位。
class KitchenRound {
 public:
  bool StartLevel(const ReviewLevel& level) {
    const auto orders = KitchenOrders(level);
    return !orders.orders.empty() && Start(orders, ScoringMode::Streak);
  }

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
    }, player_index);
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
