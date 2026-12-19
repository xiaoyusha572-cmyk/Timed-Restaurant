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
      return std::string(result.playerPoints[0] && result.playerPoints[1]
                             ? "接力完成 #" : "已交付 #") +
             std::to_string(result.orderId) + "  P1 +" + std::to_string(result.playerPoints[0]) +
             "  P2 +" + std::to_string(result.playerPoints[1]) +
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
  if (FindMarker(rows, 'P').x >= 0 &&
      !stations.AddStation(kSecondPlatingId, StationKind::Plating))
    return false;
  return FindMarker(rows, 'T').x < 0 ||
         stations.EnableRelocation(kStoveStation, kStoveInterval);
}

// A read-only hint. B remains responsible for accepting an interaction.
std::string ActionHint(const FoodStations& stations, int id, int hand) {
  if (id == kServeStation) return stations.GetPlate(hand) ? "提交餐盘" : "请先拿盘";
  StationSnapshot state{};
  if (!id || !stations.ReadStation(id, state)) return "";
  if (state.relocation == RelocationStage::Moving) return "移位中";
  if (state.kind == StationKind::Supply) {
    if (hand) return "请先空手";
    return std::string("取") + SupplyName(id);
  }
  if (id == kWasteStation) return hand ? "丢弃手中物" : "手中为空";
  const auto* food = stations.GetIngredient(hand);
  if (state.kind == StationKind::Plating) {
    if (!hand) return state.item ? "取餐盘" : "装盘台空";
    if (stations.GetPlate(hand)) return state.item ? "已有餐盘" : "放回餐盘";
    return food && food->state == IngredientState::Prepared ? "装盘" : "先加工";
  }
  if (state.item && hand) return "工位已占用";
  switch (state.processing) {
    case ProcessingStage::AwaitingChop: return "切配";
    case ProcessingStage::Heating: return "烤制中";
    case ProcessingStage::Steaming: return "蒸制中";
    case ProcessingStage::Ready: return "取出食材";
    case ProcessingStage::Burned: return "清理焦食";
    default: break;
  }
  if (!hand) return "工位为空";
  if (!food) return "请拿食材";
  if (id == kChopStation)
    return food->state == IngredientState::Raw ? "放上砧板" : "已加工";
  for (auto step : food->steps)
    if (step == Step::Steam || step == Step::Heat) return "已加热";
  return id == kSteamerStation ? "放入蒸锅" : "放入烤炉";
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
                       StationActionFeedback* event, DeliveryResult* delivery) {
  std::string feedback;
  if (event) *event = {};
  auto handle = [&](const StationRequest& request) -> StationReply {
    const auto actor = static_cast<unsigned>(request.player);
    if (event) event->station = request.station_id;
    if (request.station_id == kServeStation) {
      const auto result = round.SubmitHeldPlate(actor, request.held_item_id);
      if (delivery) *delivery = result;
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
