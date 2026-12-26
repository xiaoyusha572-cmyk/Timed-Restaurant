#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_STATION_ACTIONS_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_STATION_ACTIONS_H_

#include <string>

#include "Map/review_levels.h"
#include "OrderFlow/kitchen_round.h"
#include "Player/player_interaction.h"

namespace kitchen {
constexpr int kSteamerStation = 4;
constexpr int kStoveStation = 7;

bool RegisterKitchenStations(FoodStations& stations, const ReviewLayout& rows);
std::string ActionHint(const FoodStations& stations, int id, int hand);
std::string HeldName(const FoodStations& stations, int id);

struct StationActionFeedback {
  StationId station = 0;
  InteractionStatus status = InteractionStatus::UnknownStation;
  bool accepted = false;
};

std::string InteractAt(KitchenRound& round, PlayerHands& hands, Player player,
                       const KitchenMap& map, Cell cell, Facing facing,
                       StationActionFeedback* event = nullptr,
                       DeliveryResult* delivery = nullptr);
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_STATION_ACTIONS_H_
