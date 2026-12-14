#include <cstdlib>
#include <iostream>
#include <memory>

#include "Map/review_levels.h"
#include "OrderFlow/kitchen_round.h"
#include "Player/player_interaction.h"

namespace {
using namespace kitchen;

void Check(bool condition, const char* message) {
  if (condition) return;
  std::cerr << message << '\n';
  std::exit(1);
}

void CheckScheduledOrders() {
  OrderFlow flow;
  Check(flow.Start({20, 30, {{"grilled-meat", 1}},
                    {{2, {"garden-salad", 2}}, {4, {"roasted-tomato", 5}}}}),
        "Start scheduled orders");
  flow.Advance(6);
  const auto hud = flow.GetHud();
  Check(hud.orders.size() == 3 && hud.orders[0].status == OrderStatus::Expired &&
            hud.orders[1].status == OrderStatus::Expired &&
            hud.orders[2].remainingSeconds == 3,
        "A long frame ages each scheduled order from its own opening");
  Check(flow.Restart() && flow.GetHud().orders.size() == 1,
        "Restart clears generated orders");
  flow.Advance(2);
  Check(flow.GetHud().orders.size() == 2 && flow.GetHud().orders[1].remainingSeconds == 2,
        "Restart replays the schedule");
}

struct KitchenTest {
  KitchenRound round;
  PlayerHands hands;
  std::unique_ptr<KitchenMap> map;

  // 从关卡里找实际可站的相邻格，换图后不依赖上一张图的坐标。
  template <class Handler>
  InteractionOutcome Interact(Player player, int station, Handler handler) {
    for (int y = 0; y < map->Height(); ++y) {
      for (int x = 0; x < map->Width(); ++x) {
        if (!map->Walkable({x, y})) continue;
        for (auto face : {Facing::Up, Facing::Down, Facing::Left, Facing::Right}) {
          if (map->StationInFront({x, y}, face) == station) {
            return hands.Interact(player, *map, {x, y}, face, handler);
          }
        }
      }
    }
    return InteractionOutcome::kNoStation;
  }

  void Use(Player player, int station, InteractionStatus expected) {
    const auto outcome = Interact(player, station,
        [&](const StationRequest& request) {
          const auto result = round.Stations().TryInteract(
              {static_cast<unsigned>(request.player), request.station_id, request.held_item_id});
          Check(result.status == expected, "Unexpected food-station response");
          return StationReply{result.Accepted(), result.heldItem};
        });
    Check(outcome == InteractionOutcome::kAccepted, "Player accepts the station response");
  }

  void Chop(Player player, int supply_id) {
    Use(player, supply_id, InteractionStatus::Supplied);
    Use(player, 6, InteractionStatus::PlacedForChopping);
    Use(player, 6, InteractionStatus::Chopped);
    Use(player, 6, InteractionStatus::Taken);
  }

  void PlateAndTake(Player player) {
    Use(player, 9, InteractionStatus::Plated);
    Use(player, 9, InteractionStatus::Taken);
  }

  DeliveryResult Serve(Player player) {
    DeliveryResult result{DeliveryStatus::None, 0, 0};
    Interact(player, 10, [&](const StationRequest& request) {
      result = round.SubmitHeldPlate(static_cast<unsigned>(request.player), request.held_item_id);
      const bool served = result.status == DeliveryStatus::Served;
      return StationReply{served, served ? kNoFoodItem : request.held_item_id};
    });
    return result;
  }
};

void CheckKitchenRound(const ReviewLevel& level) {
  KitchenTest test;
  test.map = LoadReviewLevel(level.id);
  auto& round = test.round;
  auto& stations = round.Stations();
  Check(test.map && stations.AddStation(1, StationKind::Supply, Ingredient::Meat) &&
            stations.AddStation(2, StationKind::Supply, Ingredient::Tomato) &&
            stations.AddStation(3, StationKind::Supply, Ingredient::Lettuce) &&
            stations.AddStation(6, StationKind::CuttingBoard) &&
            stations.AddStation(7, StationKind::Stove) && stations.AddStation(9, StationKind::Plating),
        "Create map and food stations");
  Check(round.Start({20, 75, {{"grilled-meat", 8}, {"grilled-meat", 7}},
                     {{2, {"garden-salad", 9}}, {4, {"roasted-tomato", 9}}}}),
        "Start kitchen round");
  const auto p1 = Player::One;
  const auto p2 = Player::Two;
  test.Use(p1, 1, InteractionStatus::Supplied);
  test.Use(p1, 7, InteractionStatus::StartedHeating);
  round.Advance(1);
  round.TogglePause();
  StationSnapshot stove{};
  Check(round.Advance(10) == 0 && round.GetHud().remainingSeconds == 19 &&
            round.GetHud().orders.size() == 2 && round.GetHud().orders[1].remainingSeconds == 6 &&
            stations.ReadStation(7, stove) && stove.progress == 1.0 / 3.0,
        "Pause freezes the round, pending orders, active orders and the stove");
  round.TogglePause();
  round.Advance(2);
  test.Use(p1, 7, InteractionStatus::Taken);
  test.PlateAndTake(p1);
  const auto meat_plate = test.hands.HeldItem(p1);
  Check(round.SubmitHeldPlate(1, meat_plate).status == DeliveryStatus::PlateUnavailable &&
            round.GetHud().score == 0 && stations.GetPlate(meat_plate), "Reject another player's plate");
  Check(test.Serve(p1).orderId == 2 && test.hands.HeldItem(p1) == kEmptyHand &&
            !stations.GetPlate(meat_plate) && round.GetHud().orders[0].status == OrderStatus::Active,
        "Only the first deadline settles and both hand inventories are cleared");

  test.Chop(p1, 3);
  test.Use(p1, 9, InteractionStatus::Plated);
  test.Chop(p2, 2);
  test.PlateAndTake(p2);
  Check(test.Serve(p2).points == 30, "Serve two-ingredient salad assembled by both players");
  test.Chop(p1, 2);
  test.Use(p1, 7, InteractionStatus::StartedHeating);
  round.Advance(3);
  test.Use(p1, 7, InteractionStatus::Taken);
  test.PlateAndTake(p1);
  Check(test.Serve(p1).points == 25 && round.GetHud().score == 75, "Serve chopped and roasted tomato");

  test.Chop(p2, 1);
  test.PlateAndTake(p2);
  const auto rejected = test.hands.HeldItem(p2);
  Check(test.Serve(p2).status == DeliveryStatus::InvalidRecipe && round.GetHud().score == 75 &&
            test.hands.HeldItem(p2) == rejected && stations.GetPlate(rejected),
        "Rejected delivery keeps the dish and hand without scoring");
  test.Use(p1, 1, InteractionStatus::Supplied);
  test.Use(p1, 7, InteractionStatus::StartedHeating);
  Check(round.Restart() && round.GetHud().remainingSeconds == 20 && round.GetHud().score == 0 &&
            stations.ReadStation(7, stove) && stove.item == kNoFoodItem && !stations.GetPlate(rejected),
        "Restart resets C and B");
}
}  // namespace

int main() {
  CheckScheduledOrders();
  for (const auto& level : ReviewLevels()) {
    CheckKitchenRound(level);
    std::cout << level.name << ": three dishes passed\n";
  }
}
