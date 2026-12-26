#pragma once

#include <string>

#include "Map/review_levels.h"
#include "OrderFlow/kitchen_round.h"
#include "Player/player_interaction.h"

namespace kitchen {
constexpr int kSteamerStation = 4;
constexpr int kStoveStation = 7;

// 按当前地图注册工位
bool RegisterKitchenStations(FoodStations& stations, const ReviewLayout& rows);
std::string ActionHint(const FoodStations& stations, int id, int hand);
std::string HeldName(const FoodStations& stations, int id);

// 这次操作对应的工位和处理结果
struct StationActionFeedback {
  StationId station = 0;
  InteractionStatus status = InteractionStatus::UnknownStation;
  bool accepted = false;
};

// 尝试操作面前的工位，并返回给玩家看的提示
std::string InteractAt(KitchenRound& round, PlayerHands& hands, Player player,
                       const KitchenMap& map, Cell cell, Facing facing,
                       StationActionFeedback* event = nullptr,
                       DeliveryResult* delivery = nullptr);
}
