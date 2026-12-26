#include "Player/station_actions.h"

#include "Map/stove_route.h"

namespace kitchen {
namespace {
constexpr int kChopStation = 6;
constexpr int kWasteStation = 8;
constexpr int kServeStation = 10;

// 出餐结果对应的提示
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

// 每种工位操作对应的提示
const char* StationFeedback(InteractionStatus status) {
  switch (status) {
    case InteractionStatus::PlacedForChopping:
      return "已放好，再按一次切配";
    case InteractionStatus::Chopped:
      return "好刀工！";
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
    case InteractionStatus::NeedsChopping:
      return "请先到砧板切配";
    case InteractionStatus::HandOccupied:
      return "请先放下手里的物品";
    case InteractionStatus::StationEmpty:
      return "工位为空";
    case InteractionStatus::StationOccupied:
      return "工位已占用";
    case InteractionStatus::Discarded:
      return "已丢弃手里的物品";
    case InteractionStatus::TakenBurned:
      return "已取出焦食，请丢进垃圾桶";
    case InteractionStatus::IngredientPlaced:
      return "已暂放生料，空手可取";
    case InteractionStatus::ReturnedToSupply:
      return "已放回原料";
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
}

// 按地图标记注册工位，缺少的可选工位直接跳过
bool RegisterKitchenStations(FoodStations& stations, const ReviewLayout& rows) {
  if (FindMarker(rows, '4').x >= 0 &&
      !stations.AddStation(kSteamerStation, StationKind::Steamer))
    return false;
  if (!stations.AddStation(kWasteStation, StationKind::WasteBin)) return false;
  for (char marker : std::string("1235C")) {
    if (FindMarker(rows, marker).x >= 0 &&
        !stations.AddMenuSupply(LayoutStationId(marker)))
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

// 根据手里的物品和工位状态提示下一步操作
std::string ActionHint(const FoodStations& stations, int id, int hand) {
  if (id == kServeStation) return stations.GetPlate(hand) ? "提交餐盘" : "请先拿盘";
  StationSnapshot state{};
  if (!id || !stations.ReadStation(id, state)) return "";
  if (state.relocation == RelocationStage::Moving) return "移位中";
  const auto* food = stations.GetIngredient(hand);
  const bool burned = food && food->state == IngredientState::Burned;
  if (burned && id != kWasteStation) return "请丢进垃圾桶";
  if (state.kind == StationKind::Supply) {
    if (hand) {
      return food && food->ingredient == state.supplied && food->state == IngredientState::Raw
          ? "放回原料" : "请先空手";
    }
    return std::string("取") + SupplyName(id);
  }
  if (id == kWasteStation) return hand ? "丢弃手中物" : "手中为空";
  if (state.kind == StationKind::Plating) {
    const bool parked = stations.GetIngredient(state.item) != nullptr;
    if (!hand) {
      if (parked) return "取回生料";
      const auto* plate = stations.GetPlate(state.item);
      if (!plate) return "装盘台空";
      const auto guide = InspectPlate(*plate);
      if (guide.missing) return "取盘 · 缺" + CookingSteps(*guide.missing);
      return guide.recipe ? "取盘 · " + guide.recipe->name : "取盘 · 做法不符";
    }
    if (parked) return "台上已有生料";
    if (stations.GetPlate(hand)) return state.item ? "已有餐盘" : "放回餐盘";
    if (food && food->state == IngredientState::Raw) {
      return state.item ? "请找空台暂放" : "暂放生料";
    }
    return "装盘";
  }
  if (state.item && hand) return "工位已占用";
  switch (state.processing) {
    case ProcessingStage::AwaitingChop: return "切配";
    case ProcessingStage::Heating: return "烤制中";
    case ProcessingStage::Steaming: return "蒸制中";
    case ProcessingStage::Ready: return "取出食材";
    case ProcessingStage::Burned: return "取出焦食";
    default: break;
  }
  if (!hand) return "工位为空";
  if (!food) return "请拿食材";
  if (id == kChopStation)
    return food->state == IngredientState::Raw ? "放上砧板" : "已加工";
  switch (TimedLoadStatus(state.kind, *food)) {
    case InteractionStatus::NeedsChopping: return "先到砧板切配";
    case InteractionStatus::StartedSteaming: return "放入蒸锅";
    case InteractionStatus::StartedHeating: return "放入烤炉";
    default: return "不适合在这里加工";
  }
}

// 手持物名称和加工状态
std::string HeldName(const FoodStations& stations, int id) {
  if (id == kEmptyHand) return "空";
  const auto tag = " #" + std::to_string(id);
  if (const auto* plate = stations.GetPlate(id)) {
    const auto guide = InspectPlate(*plate);
    // 组合菜还没配齐时，标出缺少的食材
    if (guide.missing)
      return std::string(IngredientName(plate->front().ingredient)) + "已装盘 · 缺" +
             CookingSteps(*guide.missing) + tag;
    if (guide.recipe) return guide.recipe->name + tag;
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
  if (food->state == IngredientState::Burned) return name + "·已烧焦" + tag;
  for (auto step : food->steps) {
    switch (step) {
      case Step::Chop: name += "·已切"; break;
      case Step::Heat: name += "·已烤"; break;
      case Step::Steam: name += "·已蒸"; break;
    }
  }
  return name + tag;
}

// 操作由工位处理，成功后才更新手里的物品
std::string InteractAt(KitchenRound& round, PlayerHands& hands, Player player,
                       const KitchenMap& map, Cell cell, Facing facing,
                       StationActionFeedback* event, DeliveryResult* delivery) {
  std::string feedback;
  if (event) *event = {};
  auto handle = [&](const StationRequest& request) -> StationReply {
    const auto actor = static_cast<unsigned>(request.player);
    if (event) event->station = request.station_id;
    // 出餐口要先匹配订单，其他工位直接处理取放
    if (request.station_id == kServeStation) {
      const auto result = round.SubmitHeldPlate(actor, request.held_item_id);
      if (delivery) *delivery = result;
      feedback = DeliveryFeedback(result);
      // 交了半成品时保留餐盘，方便继续补料
      if (result.status == DeliveryStatus::InvalidRecipe) {
        const auto* plate = round.Stations().GetPlate(request.held_item_id);
        if (plate) {
          const auto guide = InspectPlate(*plate);
          if (guide.missing) feedback = "还缺" + CookingSteps(*guide.missing) + "，餐盘已保留";
        }
      }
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
    const auto* rejectedFood = result.status == InteractionStatus::InvalidItem
        ? round.Stations().GetIngredient(result.heldItem) : nullptr;
    feedback = rejectedFood && rejectedFood->state == IngredientState::Burned
        ? "焦食请丢进垃圾桶" : StationFeedback(result.status);
    return {result.Accepted(), result.heldItem};
  };
  if (hands.Interact(player, map, cell, facing, handle) ==
      InteractionOutcome::kNoStation)
    return "前方没有工位";
  return feedback;
}
}
