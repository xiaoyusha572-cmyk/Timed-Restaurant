#include "Player/station_actions.h"

#include "Map/stove_route.h"

namespace kitchen {
namespace {
constexpr int kChopStation = 6;
constexpr int kWasteStation = 8;
constexpr int kServeStation = 10;

std::string DeliveryFeedback(const DeliveryResult& result) {
  switch (result.status) {
    case DeliveryStatus::Served:
      return "已交付 #" + std::to_string(result.orderId) + " +" +
             std::to_string(result.points) +
             (result.bonus ? "  连单 +" + std::to_string(result.bonus) : "");
    case DeliveryStatus::RoundInactive: return "本局已暂停或结束";
    case DeliveryStatus::Burned: return "食物已烧焦";
    case DeliveryStatus::InvalidRecipe: return "做法不符，餐盘已保留";
    case DeliveryStatus::OrderExpired: return "订单已超时，餐盘已保留";
    case DeliveryStatus::NoActiveOrder: return "暂无这道菜的订单";
    case DeliveryStatus::PlateUnavailable: return "请先拿到餐盘";
    case DeliveryStatus::None: return "";
  }
  return "";
}

const char* StationFeedback(InteractionStatus status, int station_id) {
  switch (status) {
    case InteractionStatus::PlacedForChopping:
      return "已放好，再按一次切配";
    case InteractionStatus::Chopped:
      return "切好了，可以取走";
    case InteractionStatus::StartedHeating:
      return "加热 3 秒熟，6 秒烧焦";
    case InteractionStatus::StillHeating:
      return "还在加热";
    case InteractionStatus::StartedSteaming:
      return "开始蒸制，4 秒后取出";
    case InteractionStatus::StillSteaming:
      return "还没蒸好";
    case InteractionStatus::StationMoving:
      return "工位移动中，稍后再试";
    case InteractionStatus::InvalidItem:
      return "这件物品不能在这里加工";
    case InteractionStatus::StationEmpty:
      return "工位为空";
    case InteractionStatus::StationOccupied:
      return "工位已占用";
    case InteractionStatus::Discarded:
      return station_id == kWasteStation
          ? "已丢弃手里的物品" : "已清理烧焦的食材";
    case InteractionStatus::Taken:
    case InteractionStatus::Supplied:
      return "已取走";
    case InteractionStatus::Plated:
      return "已装盘";
    case InteractionStatus::PlatePlaced:
      return "已放回餐盘";
    default: return "当前无法操作";
  }
}
}  // namespace

bool RegisterKitchenStations(FoodStations& stations, const ReviewLayout& rows) {
  if (FindMarker(rows, '4').x >= 0 &&
      !stations.AddStation(kSteamerStation, StationKind::Steamer))
    return false;
  if (!stations.AddStation(kWasteStation, StationKind::WasteBin)) return false;
  for (char marker : std::string("1235C")) {
    if (FindMarker(rows, marker).x >= 0 &&
        !stations.AddMenuSupplyStation(LayoutStationId(marker)))
      return false;
  }
  if (!stations.AddStation(kChopStation, StationKind::CuttingBoard) ||
      !stations.AddStation(kStoveStation, StationKind::Stove) ||
      !stations.AddStation(9, StationKind::Plating))
    return false;
  return FindMarker(rows, 'T').x < 0 ||
         stations.EnableRelocation(kStoveStation, kStoveInterval);
}

// 同一份食材换人接手时，手里的编号和加工状态都能看见。
std::string HeldName(const FoodStations& stations, int id) {
  if (id == kEmptyHand) return "空";
  const auto tag = " #" + std::to_string(id);
  if (const auto* plate = stations.GetPlate(id)) {
    const auto* recipe = RecognizeRecipe(*plate);
    if (recipe) return recipe->name + tag;
    std::string name = "餐盘 ";
    for (std::size_t i = 0; i < plate->size() && i < 2; ++i) {
      if (i) name += "＋";
      name += IngredientName((*plate)[i].ingredient);
    }
    if (plate->size() > 2) name += "…";
    return name + tag;
  }
  const auto* food = stations.GetIngredient(id);
  if (!food) return "空";
  std::string name = IngredientName(food->ingredient);
  for (auto step : food->steps) {
    switch (step) {
      case Step::Chop: name += "·已切"; break;
      case Step::Heat: name += "·已烤"; break;
      case Step::Steam: name += "·已蒸"; break;
    }
  }
  return name + tag;
}

// The handler runs synchronously. Only PlayerHands commits an accepted ID.
std::string InteractAt(KitchenRound& round, PlayerHands& hands, Player player,
                       const KitchenMap& map, Cell cell, Facing facing,
                       StationActionFeedback* event) {
  std::string feedback;
  if (event) *event = {};
  auto handle = [&](const StationRequest& request) -> StationReply {
    const auto actor = static_cast<unsigned>(request.player);
    if (event) event->station = request.station_id;
    if (request.station_id == kServeStation) {
      const auto result = round.SubmitHeldPlate(actor, request.held_item_id);
      feedback = DeliveryFeedback(result);
      const bool served = result.status == DeliveryStatus::Served;
      if (event) event->accepted = served;
      return {served, kEmptyHand};
    }
    const auto result = round.Stations().TryInteract(
        {actor, request.station_id, request.held_item_id});
    if (event) {
      event->status = result.status;
      event->accepted = result.Accepted();
    }
    feedback = StationFeedback(result.status, request.station_id);
    return {result.Accepted(), result.heldItem};
  };
  if (hands.Interact(player, map, cell, facing, handle) ==
      InteractionOutcome::kNoStation)
    return "前方没有工位";
  return feedback;
}
}  // namespace kitchen
