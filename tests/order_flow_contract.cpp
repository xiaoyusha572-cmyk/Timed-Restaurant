#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>

#include "Map/review_level_editor.h"
#include "Map/review_levels.h"
#include "Map/stove_route.h"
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

void CheckStreaks() {
  OrderFlow flow;
  const Plate meat{{Ingredient::Meat, IngredientState::Prepared, {Step::Heat}}};
  const RoundConfig config{90, 75, std::vector<OrderSeed>(6, {"grilled-meat", 85}), {}};
  Check(flow.Start(config, ScoringMode::Streak), "Start a shared streak round");
  Check(flow.SubmitPlate(meat).bonus == 0, "First plate earns base points");
  flow.Advance(19);
  flow.Pause();
  Check(flow.Advance(40) == 0 && flow.GetHud().streakSeconds == 1,
        "Pause freezes the streak window");
  flow.Resume();
  Check(flow.SubmitPlate(meat, [] { return false; }).bonus == 0 &&
            flow.GetHud().streak == 1 && flow.GetHud().score == 20,
        "Failure to consume a plate never awards a bonus");
  Check(flow.SubmitPlate(meat).bonus == 5 && flow.SubmitPlate(meat).bonus == 10 &&
            flow.GetHud().score == 75 && flow.GetHud().targetReached,
        "Three orders reach the target including the streak bonus");
  Check(flow.SubmitPlate(meat).bonus == 10, "Streak bonus caps at ten");
  flow.Advance(20);
  Check(flow.SubmitPlate(meat).bonus == 0, "Exactly twenty seconds ends a streak");
  flow.SubmitPlate({});
  Check(flow.GetHud().streak == 0 && flow.GetHud().bestStreak == 4,
        "Wrong dish clears current streak and preserves the record");
  Check(flow.Restart() && flow.GetHud().bonusTotal == 0 && flow.GetHud().bestStreak == 0,
        "Restart clears all bonuses");
  flow.SubmitPlate(meat);
  flow.AddOrder({"garden-salad", 1});
  flow.Advance(1);
  Check(flow.GetHud().streak == 0 && flow.SubmitPlate(meat).bonus == 0 &&
            flow.SubmitPlate(meat).bonus == 5, "Expiry breaks streak after restart");
  Check(flow.Advance(150) == 89 && flow.Status() == RoundStatus::Finished &&
            flow.GetHud().score == 65 && flow.GetHud().streak == 0,
        "Round end stops time and retains the final score");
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
    DeliveryResult result{DeliveryStatus::None, 0, 0, 0};
    Interact(player, 10, [&](const StationRequest& request) {
      result = round.SubmitHeldPlate(static_cast<unsigned>(request.player), request.held_item_id);
      const bool served = result.status == DeliveryStatus::Served;
      return StationReply{served, served ? kNoFoodItem : request.held_item_id};
    });
    return result;
  }
};

void CheckSteamOrders() {
  OrderFlow flow;
  Check(flow.Start(KitchenOrders(false)), "Load original kitchen");
  flow.Advance(120);
  for (const auto& order : flow.GetHud().orders)
    Check(order.recipe.id != "steamed-tomato", "No steam orders without a steamer");

  const Plate steamed{{Ingredient::Tomato, IngredientState::Prepared, {Step::Chop, Step::Steam}}};
  const Plate roasted{{Ingredient::Tomato, IngredientState::Prepared, {Step::Chop, Step::Heat}}};
  Check(flow.Start({60, 25, {{"steamed-tomato", 4}}, {}}), "Start steam-only order");
  bool consumed = false;
  auto consume = [&]() { consumed = true; return true; };
  Check(flow.SubmitPlate(roasted, consume).status == DeliveryStatus::NoActiveOrder &&
        !consumed, "Roast cannot fill a steam order");
  Check(flow.SubmitPlate({{Ingredient::Tomato, IngredientState::Prepared, {Step::Steam}}},
                         consume).status == DeliveryStatus::InvalidRecipe && !consumed,
        "Steaming alone skips the cutting board");
  flow.Advance(4);
  Check(flow.SubmitPlate(steamed, consume).status == DeliveryStatus::OrderExpired &&
        !consumed && flow.GetHud().score == 0, "Expired steam order leaves the plate intact");
  Check(flow.Start(KitchenOrders(true)), "Start kitchen with steamer");
  flow.Advance(99);
  Check(flow.SubmitPlate(steamed).status == DeliveryStatus::OrderExpired, "Wait for the next order");
  flow.Advance(1);
  Check(flow.SubmitPlate(steamed).points == 25, "New steam order opens at 100 seconds");
  Check(flow.Start(KitchenOrders(true), ScoringMode::Streak) &&
        flow.SubmitPlate(roasted).bonus == 0 && flow.SubmitPlate(steamed).bonus == 5 &&
        flow.GetHud().score == 55, "Roast and steam count as separate orders in one streak");
}

void CheckSteamer(const ReviewLevel& level) {
  // 两张原图开局都有蒸锅和垃圾桶，不需要先在编辑器里放置。
  ReviewLevelEditor editor(level);
  const Cell bin = FindMarker(level.layout, '8');
  const Cell steamer = FindMarker(level.layout, '4');
  Check(bin.x >= 0 && steamer.x >= 0 && !editor.ToggleSteamer(bin) &&
        !editor.SetWall(bin, true), "Protect the default waste bin");
  std::stringstream saved;
  Check(editor.Save(saved) && editor.ToggleSteamer(steamer) && editor.Build() &&
        editor.Load(saved) && editor.Layout() == level.layout, "Reload default stations");
  KitchenTest test;
  test.map = editor.Build();
  auto& round = test.round;
  auto& stations = round.Stations();
  Check(test.map && stations.AddStation(1, StationKind::Supply, Ingredient::Meat) &&
        stations.AddStation(2, StationKind::Supply, Ingredient::Tomato) &&
        stations.AddStation(6, StationKind::CuttingBoard) &&
        stations.AddStation(4, StationKind::Steamer) && stations.AddStation(8, StationKind::WasteBin) &&
        stations.AddStation(9, StationKind::Plating) && stations.AddStation(7, StationKind::Stove) &&
        stations.EnableRelocation(7, 12) && round.Start(KitchenOrders(true), ScoringMode::Streak),
        "Start a round with the steamer and moving stove");
  const auto p1 = Player::One;
  const auto p2 = Player::Two;
  test.Chop(p1, 2);
  test.Use(p1, 4, InteractionStatus::StartedSteaming);
  round.Advance(2);
  round.TogglePause();
  StationSnapshot state{};
  Check(round.Advance(20) == 0 && stations.ReadStation(4, state) && state.progress == 0.5 &&
        !stations.BeginRelocation(7), "Pause freezes steaming and relocation");
  round.TogglePause();
  round.Advance(1);
  Check(stations.TryInteract({1, 4, kNoFoodItem}).status == InteractionStatus::StillSteaming,
        "Cannot take food at three seconds");
  round.Advance(1);
  test.Use(p2, 4, InteractionStatus::Taken);
  test.PlateAndTake(p2);
  auto plate = test.hands.HeldItem(p2);
  Check(test.Serve(p2).points == 25 && !stations.GetPlate(plate) &&
        test.Serve(p2).status == DeliveryStatus::PlateUnavailable && round.GetHud().score == 25,
        "P2 serves P1's tomato once after four effective seconds");
  // 第 9 秒放肉，第 12 秒炉子要换位置，等挡路的玩家走开再取。
  auto rows = level.layout;
  const Cell target = FindMarker(rows, 'T');
  const PlayerPosition blocked{(target.x + 0.5f) * kTileSize, (target.y + 0.5f) * kTileSize};
  const PlayerPosition clear{100, 100};
  round.Advance(5);
  test.Use(p2, 1, InteractionStatus::Supplied);
  const auto meat = test.hands.HeldItem(p2);
  test.Use(p2, 7, InteractionStatus::StartedHeating);
  round.Advance(3);
  Check(!UpdateStove(stations, *test.map, rows, {{blocked, clear}}) &&
        UpdateStove(stations, *test.map, rows, {{clear, clear}}) &&
        test.map->StationAt(target) == 7, "Stove retries at the actual route endpoint");
  test.Use(p1, 7, InteractionStatus::Taken);
  Check(test.hands.HeldItem(p1) == meat, "Another player collects the same meat");
  test.PlateAndTake(p1);
  const auto served = test.Serve(p1);
  Check(served.points == 20 && served.bonus == 5 && round.GetHud().score == 50,
        "Meat served after relocation continues the shared streak");
  test.Use(p1, 2, InteractionStatus::Supplied);
  test.Use(p1, 8, InteractionStatus::Discarded);
  Check(test.hands.HeldItem(p1) == kEmptyHand && round.Restart() &&
        stations.ReadStation(4, state) && state.processing == ProcessingStage::Idle &&
        stations.ReadStation(7, state) && state.relocation == RelocationStage::Waiting &&
        round.GetHud().score == 0,
        "Discard food and reset steamer, relocation timer and score");
}

void CheckKitchenRound(const ReviewLevel& level, ScoringMode mode) {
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
                     {{2, {"garden-salad", 9}}, {4, {"roasted-tomato", 9}}}}, mode),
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
  // P1 交烤肉，P2 接着交沙拉，两个人的连单要算在一起。
  const bool streak = mode == ScoringMode::Streak;
  const auto salad = test.Serve(p2);
  Check(salad.points == 30 && salad.bonus == (streak ? 5 : 0),
        "Serve two-ingredient salad assembled by both players");
  test.Chop(p1, 2);
  test.Use(p1, 7, InteractionStatus::StartedHeating);
  round.Advance(3);
  test.Use(p1, 7, InteractionStatus::Taken);
  test.PlateAndTake(p1);
  const auto tomato = test.Serve(p1);
  const int total = streak ? 90 : 75;
  Check(tomato.points == 25 && tomato.bonus == (streak ? 10 : 0) &&
            round.GetHud().score == total && round.GetHud().bonusTotal == total - 75,
        "Serve chopped and roasted tomato and check shared score");

  test.Chop(p2, 1);
  test.PlateAndTake(p2);
  const auto rejected = test.hands.HeldItem(p2);
  Check(test.Serve(p2).status == DeliveryStatus::InvalidRecipe && round.GetHud().score == total &&
            round.GetHud().streak == 0 &&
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
  CheckStreaks();
  CheckSteamOrders();
  for (const auto& level : ReviewLevels()) {
    CheckSteamer(level);
    CheckKitchenRound(level, ScoringMode::Standard);
    CheckKitchenRound(level, ScoringMode::Streak);
    std::cout << level.name << ": steam and relocation passed, original dishes 75/90\n";
  }
}
