#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>

#include "Map/review_level_editor.h"
#include "Map/review_levels.h"
#include "Map/stove_route.h"
#include "OrderFlow/kitchen_round.h"
#include "OrderFlow/order_alerts.h"
#include "Player/player_interaction.h"

namespace {
using namespace kitchen;

void Check(bool condition, const char* message) {
  if (condition) return;
  std::cerr << message << '\n';
  std::exit(1);
}

// 到了发单时间却没有空位时，等空出位置再发单
void Check_Schedule() {
  OrderFlow flow;
  Check(flow.Start({20, 30, {{"honey-ribs", 1}},
                    {{2, {"century-cucumber", 2}}, {4, {"garlic-eggplant", 5}}}}),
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

// 同一个订单的临期提醒只响一次
void Check_Alerts() {
  OrderFlow flow;
  OrderAlerts alerts;
  auto sound = [&]() {
    const auto* cue = alerts.Update(flow.GetHud());
    return std::string(cue ? cue : "");
  };
  Check(flow.Start({40, 75, {{"honey-ribs", 20}, {"steamed-kabocha", 20}},
                    {{25, {"honey-ribs", 15}}}}), "Alert test");
  flow.Pause();
  Check(sound().empty(), "No cue during opening instructions");
  flow.Resume();
  Check(sound() == "new" && sound().empty(), "One sound for the opening batch");
  flow.Advance(4.9);
  Check(sound().empty(), "No early warning");
  flow.Pause();
  flow.Advance(20);
  Check(sound().empty(), "Pause leaves the deadline frozen");
  flow.Resume();
  flow.Advance(.2);
  Check(sound() == "warning" && sound().empty(), "One warning across two deadlines");
  flow.Pause();
  flow.Resume();
  Check(sound().empty(), "Resume must not repeat the warning");
  flow.Advance(14.9);
  Check(sound() == "expired" && sound().empty(), "Coalesce simultaneous expiries");
  flow.Advance(5);
  Check(sound() == "new", "Short new order only plays its arrival");
  flow.Advance(12);
  for (int i = 3; i > 0; --i) {
    Check(sound() == "tick" && sound().empty(), "One tick per final second");
    flow.Advance(1);
  }
  Check(flow.Status() == RoundStatus::Finished && sound().empty(), "Leave room for closing bell");
  alerts = OrderAlerts{};
  Check(flow.Restart() && sound() == "new", "Restart clears all previous cues");
}

// 分别在截止前一刻和恰好到点时交单，再试一次超时交单
void Check_Deadline() {
  Plate ribs{{Ingredient::Ribs, IngredientState::Prepared, {Step::Heat}}};
  ribs.front().contributions.processing.push_back({Step::Heat, 0});
  ribs.front().contributions.platedBy = 0;
  OrderFlow flow;
  Check(flow.Start({10, 20, {{"honey-ribs", 1}}}), "Deadline test");
  flow.Advance(1 - 1e-10);
  Check(flow.SubmitPlate(ribs).status == DeliveryStatus::Served, "Still valid before zero");
  flow.Advance(.01);
  Check(flow.GetHud().orders.front().status == OrderStatus::Served &&
        flow.GetHud().score == 20, "Served ticket cannot expire");
  for (int rate : {1, 10, 30, 60, 120}) {
    flow.Restart();
    for (int frame = 0; frame < rate; ++frame) flow.Advance(1.0 / rate);
    bool consumed = false;
    Check(flow.SubmitPlate(ribs, [&] { return consumed = true; }).status ==
          DeliveryStatus::OrderExpired && !consumed && flow.GetHud().score == 0,
          "No score or consumption at the deadline");
  }
  Check(flow.Start({10, 20, {{"honey-ribs", 1}}, {{1, {"honey-ribs", 2}}}}), "Reorder");
  TicketFeedback feedback;
  feedback.Update(flow.GetHud());
  flow.Advance(1);
  feedback.Update(flow.GetHud());
  Check(feedback.notices.empty() && feedback.missed, "New ticket never wears old expiry");
  Check(flow.SubmitPlate(ribs).orderId == 2, "Only the new order can receive the plate");
  feedback.Update(flow.GetHud());
  Check(feedback.Shows(2) && !feedback.Shows(1) && !feedback.missed,
        "Delivery replaces previous expiry");
}

// 订单卡换成新单时，顶栏也要撤下旧提示
void Check_TicketSync() {
  for (unsigned i = 1; i <= 4; ++i) {
    const std::string line = ServingLine(i, "honey-ribs");
    Check(!line.empty() && line == ServingLine(i+4, "honey-ribs"), "Four serving lines repeat");
    for (unsigned j = 1; j < i; ++j)
      Check(line != ServingLine(j, "honey-ribs"), "Each serving line differs");
  }
  Check(std::string(ServingLine(2, "century-cucumber")).find("趁热") == std::string::npos,
        "Cold dish never receives the hot dish line");
  OrderFlow flow;
  TicketFeedback view;
  flow.Start({50, 75, {{"honey-ribs", 20}, {"steamed-kabocha", 20},
                        {"garlic-eggplant", 22}, {"century-cucumber", 30}}});
  view.Update(flow.GetHud());
  Check(!view.backlog, "No early backlog reminder");
  flow.Advance(5);
  view.Update(flow.GetHud());
  Check(view.backlog, "Full rail with urgent dish");
  view.Update(flow.GetHud());
  Check(!view.backlog, "One reminder per backlog");
  flow.Advance(15);
  view.Update(flow.GetHud());
  Check(view.severalMissed && view.Shows(1) && view.Shows(2), "Merged ticket expiry");
  flow.Pause();
  flow.Advance(5);
  view.Update(flow.GetHud());
  Check(!view.severalMissed && view.Shows(1), "Pause freezes badges without repeated warnings");
  flow.Resume();
  flow.Advance(2);
  view.Update(flow.GetHud());
  Check(view.Shows(3) && !view.Shows(1) && !view.Shows(2), "Old cards and text retire together");
  flow.AddOrder({"steamed-kabocha", 20});
  flow.AddOrder({"honey-ribs", 20});
  flow.AddOrder({"eggplant-ribs", 20});
  view.Update(flow.GetHud());
  Check(view.notices.empty(), "Active tickets displace both badge and headline");
}

// 检查连单奖励和中断后重新计数的情况
void CheckStreaks() {
  OrderFlow flow;
  Plate meat{{Ingredient::Ribs, IngredientState::Prepared, {Step::Heat}}};
  meat[0].contributions.processing.push_back({Step::Heat, 0});
  meat[0].contributions.platedBy = 0;
  const RoundConfig config{90, 75, std::vector<OrderSeed>(4, {"honey-ribs", 85}), {}};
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
  Check(flow.GetHud().playerPoints == PlayerPoints{{60, 0}} && flow.GetHud().bonusTotal == 15,
        "Three plates of ribs give the team 75, not the cook");
  Check(flow.SubmitPlate(meat).bonus == 10, "Streak bonus caps at ten");
  flow.AddOrder({"honey-ribs", 45});
  flow.Advance(20);
  Check(flow.SubmitPlate(meat).bonus == 0, "Exactly twenty seconds ends a streak");
  flow.SubmitPlate({});
  Check(flow.GetHud().streak == 0 && flow.GetHud().bestStreak == 4,
        "Wrong dish clears current streak and preserves the record");
  Check(flow.Restart() && flow.GetHud().bonusTotal == 0 && flow.GetHud().bestStreak == 0,
        "Restart clears all bonuses");
  flow.SubmitPlate(meat);
  flow.AddOrder({"century-cucumber", 1});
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

  // 从当前地图找一个能站的相邻格，换关后位置可能不同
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

// 连续出餐或超时后，营业中仍要有三张可做的订单
void CheckRefill() {
  for (auto level : Levels()) {
    const auto base = KitchenOrders(level);
    for (bool solo : {false, true}) {
      level.solo = solo;
      const auto config = KitchenOrders(level);
      Check(config.timeLimit == (solo ? 180 : 150), "Mode duration");
      OrderFlow flow;
      Check(flow.Start(config), "Start continuous service");
      for (unsigned i = 0; i < config.refillOrders.size(); ++i)
        Check(config.refillOrders[i].timeLimit ==
              base.refillOrders[i].timeLimit * (solo ? 1.3 : 1), "Mode ticket time");
      TicketFeedback feedback;
      for (int i = 0; i < 18; ++i) {
        auto hud = flow.GetHud();
        feedback.Update(hud);
        Check(feedback.notices.empty() && hud.orders.size() == 3u + i, "Refill immediately");
        const auto& ticket = hud.orders[i];
        Plate plate;
        for (const auto& part : ticket.recipe.ingredients) {
          plate.emplace_back(part.ingredient, IngredientState::Prepared, part.steps);
          auto& log = plate.back().contributions;
          for (auto step : part.steps) log.processing.push_back({step, 0});
          log.platedBy = 0;
        }
        Check(flow.SubmitPlate(plate).orderId == ticket.id, "Quick delivery");
        const auto after = flow.GetHud();
        Check(after.orders[i+1].remainingSeconds == hud.orders[i+1].remainingSeconds &&
              after.orders.back().status == OrderStatus::Active, "Other ticket keeps deadline");
      }
      Check(flow.Restart() && flow.Pause() && flow.Advance(100) == 0 &&
            flow.GetHud().orders.size() == 3 && flow.Resume(), "Restart and pause");
      for (int second = 1; second <= config.timeLimit; ++second) {
        flow.Advance(1);
        auto hud = flow.GetHud();
        int count = 0;
        for (const auto& ticket : hud.orders)
          if (ticket.status == OrderStatus::Active) ++count;
        Check(count == (second == config.timeLimit ? 0 : 3), "Three live orders until close");
      }
    }
  }
}

// 检查交单结果和对局结束后的分数
void CheckOrders() {
  Check(RoundStars(74) == 0 && RoundStars(75) == 1 && RoundStars(104) == 1 &&
        RoundStars(105) == 2 && RoundStars(129) == 2 && RoundStars(130) == 3,
        "Star thresholds include the exact boundary");
  OrderFlow flow;
  for (auto level : Levels()) {
    auto config = KitchenOrders(level);
    Check(config.timeLimit == 150 && config.targetScore == 75, "Round settings");
    Check(flow.Start(config), "Start official level");
    if (std::string(level.id) == "corridors") {
      flow.Advance(68);
      const auto active = flow.GetHud();
      Check(active.orders.front().status == OrderStatus::Active &&
            active.orders.front().recipe.id == "honey-ribs" &&
            active.orders.front().remainingSeconds >= 10,
            "First rib order remains after steaming and slicing both pairs");
      Check(flow.Restart(), "Restart after timing check");
    }
    flow.Advance(149);
    auto hud = flow.GetHud();
    for (const auto& recipe : Recipes()) {
      bool seen = false;
      for (const auto& order : hud.orders) if (order.recipe.id == recipe.id) seen = true;
      Check(seen, "Both official schedules cover every dish even with no deliveries");
    }
    for (auto& row : level.layout)
      for (auto& tile : row) if (tile == '4' || tile == 'C') tile = '.';
    Check(flow.Start(KitchenOrders(level)), "Old layout");
    flow.Advance(149);
    for (const auto& order : flow.GetHud().orders)
      Check(order.recipe.id == "honey-ribs" || order.recipe.id == "garlic-eggplant",
            "No steam or cucumber without stations");
    level.layout.fill("............");
    Check(KitchenOrders(level).orders.empty(), "No stations, no orders");
  }
  RoundConfig full{60, 75, std::vector<OrderSeed>(4, {"honey-ribs", 25}),
                   {{1, {"century-cucumber", 30}}, {27, {"eggplant-ribs", 60}}}};
  Check(flow.Start(full), "Queue when full");
  flow.Advance(28);
  const auto hud = flow.GetHud();
  Check(hud.orders.size() == 5 && hud.orders.back().timeLimit == 30 && hud.orders.back().remainingSeconds == 27,
        "Deferred order starts at vacancy, late double steam skipped");
}

// 按食材的种类和加工顺序核对整盘菜
void CheckRecipes() {
  Check(!InspectPlate({}).recipe &&
        !InspectPlate({{Ingredient::Eggplant, IngredientState::Prepared, {Step::Steam}}}).recipe &&
        !InspectPlate({{Ingredient::Ribs, IngredientState::Burned, {Step::Heat}}}).recipe,
        "No suggestions for empty, incorrectly processed or burned food");
  const int points[] = {20, 25, 25, 40, 30};
  Check(Recipes().size() == 5, "Five recipes");
  unsigned index = 0;
  for (const auto& recipe : Recipes()) {
    Check(recipe.points == points[index++] && FindRecipe(recipe.id) == &recipe,
          "Base points and unique IDs");
    const bool pair = recipe.ingredients.size() == 2;
    Check(std::string(PlatingHint(recipe)) == (pair ? "组合装盘，出餐" : "装盘 → 出餐"),
          "Show the matching plating instruction on each recipe");
    if (recipe.id == "eggplant-ribs")
      Check(CookingSteps(recipe.ingredients[0]) == "茄子 → 切 → 蒸 4 秒" &&
            CookingSteps(recipe.ingredients[1]) == "排骨 → 蒸 4 秒", "Steps within a portion stay ordered");
    for (unsigned cook : {0u, 1u}) {
      Plate plate;
      for (const auto& part : recipe.ingredients) {
        plate.emplace_back(part.ingredient, IngredientState::Prepared, part.steps);
        auto& log = plate.back().contributions;
        for (auto step : part.steps) log.processing.push_back({step, cook});
        log.platedBy = cook;
        log.suppliedBy = 1 - cook;
      }
      const auto ready = InspectPlate(plate);
      Check(ready.recipe == &recipe && !ready.missing, "Full plate is ready");
      if (pair) {
        const auto half = InspectPlate({plate[cook]});
        Check(half.recipe == &recipe && half.missing == &recipe.ingredients[1 - cook],
              "Each first ingredient suggests its matching portion and steps");
        Check(!InspectPlate({plate[cook], plate[cook]}).recipe, "No hint for duplicate portions");
      }
      OrderFlow flow;
      Check(flow.Start({100, 75, {{recipe.id, 20}, {recipe.id, 20}}, {}}), "Start dish");
      bool consumed = false;
      auto take = [&] { consumed = true; return true; };
      auto wrong = plate;
      wrong.pop_back();
      Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Missing part");
      wrong = plate;
      wrong.front().steps.clear();
      Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Missing step");
      wrong = plate;
      wrong.front().state = IngredientState::Burned;
      Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::Burned, "Burned dish");
      wrong = plate;
      wrong.front().contributions.platedBy = -1;
      Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Missing owner");
      wrong = plate;
      wrong.front().contributions.processing[0].playerIndex = 2;
      Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Bad actor");
      if (plate.front().steps.size() == 2) {
        wrong = plate;
        std::swap(wrong.front().steps[0], wrong.front().steps[1]);
        Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Wrong order");
      }
      if (plate.size() == 2) {
        wrong = plate;
        wrong[1] = wrong[0];
        Check(flow.SubmitPlate(wrong, take).status == DeliveryStatus::InvalidRecipe, "Duplicate part");
        std::swap(plate[0], plate[1]);
      }
      Check(!consumed && flow.GetHud().score == 0, "Rejected plates stay in hand");
      const auto first = flow.SubmitPlate(plate, take, 1 - cook);
      Check(consumed && first.orderId == 1 && first.playerPoints[cook] == recipe.points - 2 &&
            first.playerPoints[1 - cook] == 2, "FIFO tie and actual server credit");
      Check(flow.SubmitPlate(plate, [] { return false; }, cook).status ==
                DeliveryStatus::PlateUnavailable && flow.GetHud().score == recipe.points,
            "Cannot score a failed collection");
      const auto solo = flow.SubmitPlate(plate, take, cook);
      Check(solo.playerPoints[cook] == recipe.points && solo.playerPoints[1 - cook] == 0,
            "Supply alone earns nothing");
      // 五道菜都换一次分工，检查加工分有没有记到实际动手的人名下
      Check(flow.Restart(), "Restart before exchanging roles");
      for (auto& item : plate) item.contributions.platedBy = 1 - cook;
      const auto relay = flow.SubmitPlate(plate, take, 1 - cook);
      const int finish = pair ? 10 : 6;
      Check(relay.playerPoints[1 - cook] == finish && relay.playerPoints[cook] == recipe.points - finish &&
            flow.GetHud().score == recipe.points, "Split processing from plating and serving");
      flow.Restart();
      flow.Advance(20);
      consumed = false;
      Check(flow.SubmitPlate(plate, take).status == DeliveryStatus::OrderExpired &&
            !consumed && flow.GetHud().score == 0, "Expired dish remains intact");
    }
  }
}

// 两人换手交单，额外的连单分只计入团队
void CheckRelay(const ReviewLevel& level) {
  for (bool reverse : {false, true}) {
    KitchenTest test;
    test.map = LoadLevel(level.id);
    auto& round = test.round;
    auto& stations = round.Stations();
    Check(test.map && stations.AddMenuSupply(1) && stations.AddMenuSupply(2) &&
          stations.AddStation(4, StationKind::Steamer) &&
          stations.AddStation(6, StationKind::CuttingBoard) &&
          stations.AddStation(9, StationKind::Plating) &&
          round.Start({90, 75, std::vector<OrderSeed>(3, {"eggplant-ribs", 80}), {}},
                      ScoringMode::Streak), "Prepare relay");
    const auto one = Player::One, two = Player::Two;
    for (int i = 0; i < 3; ++i) {
      for (auto player : {reverse ? two : one, reverse ? one : two}) {
        if (player == one) test.Chop(one, 2);
        else test.Use(two, 1, InteractionStatus::Supplied);
        test.Use(player, 4, InteractionStatus::StartedSteaming);
        round.Advance(4);
        test.Use(player, 4, InteractionStatus::Taken);
        test.Use(player, 9, InteractionStatus::Plated);
      }
      test.Use(one, 9, InteractionStatus::Taken);
      test.Use(one, 9, InteractionStatus::PlatePlaced);
      test.Use(two, 9, InteractionStatus::Taken);
      const auto id = test.hands.HeldItem(two);
      Check(round.GetHud().playerPoints == PlayerPoints{{23*i, 17*i}} &&
            round.SubmitHeldPlate(0, id).status == DeliveryStatus::PlateUnavailable &&
            stations.GetPlate(id), "No early score or theft");
      const auto served = test.Serve(two);
      Check(served.playerPoints == PlayerPoints{{23, 17}} && served.bonus == 5*i &&
            !stations.GetPlate(id) && test.Serve(two).status == DeliveryStatus::PlateUnavailable,
            "Double steam 23/17, single consumption");
    }
    const auto hud = round.GetHud();
    Check(hud.score == 135 && hud.bonusTotal == 15 &&
          hud.playerPoints == PlayerPoints{{69, 51}}, "69 + 51 + 15 = 135");
    if (reverse) continue;
    Check(round.Restart() && round.GetHud().playerPoints == PlayerPoints{},
          "Restart clears both accounts");
    test.Chop(one, 2);
    test.Use(one, 4, InteractionStatus::StartedSteaming);
    round.Advance(4);
    test.Use(two, 4, InteractionStatus::Taken);
    test.Use(two, 9, InteractionStatus::Plated);
    test.Use(one, 1, InteractionStatus::Supplied);
    test.Use(one, 4, InteractionStatus::StartedSteaming);
    round.Advance(4);
    test.Use(two, 4, InteractionStatus::Taken);
    test.Use(two, 9, InteractionStatus::Plated);
    test.Use(one, 9, InteractionStatus::Taken);
    Check(test.Serve(one).playerPoints == PlayerPoints{{32, 8}},
          "P1 processes and serves, P2 receives both 4-point plating credits");
  }
}

void CheckSteamer(const ReviewLevel& level) {
  // 两张原图开局就有蒸锅和垃圾桶
  LevelEditor editor(level);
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
  Check(test.map && stations.AddStation(1, StationKind::Supply, Ingredient::Ribs) &&
        stations.AddMenuSupply(3) &&
        stations.AddStation(6, StationKind::CuttingBoard) &&
        stations.AddStation(4, StationKind::Steamer) && stations.AddStation(8, StationKind::WasteBin) &&
        stations.AddStation(9, StationKind::Plating) && stations.AddStation(7, StationKind::Stove) &&
        stations.EnableRelocation(7, 12) && round.Start({150, 75, {{"steamed-kabocha", 70}, {"honey-ribs", 65}}, {}},
                                                     ScoringMode::Streak),
        "Start a round with the steamer and moving stove");
  const auto p1 = Player::One;
  const auto p2 = Player::Two;
  test.Chop(p1, 3);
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
  Check(test.Serve(p2).playerPoints == PlayerPoints{{19, 6}} && !stations.GetPlate(plate) &&
        test.Serve(p2).status == DeliveryStatus::PlateUnavailable && round.GetHud().score == 25,
        "P2 serves P1's pumpkin once after four effective seconds");
  // 第 9 秒放肉，第 12 秒先挡住烤炉，等人走开后再取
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
  test.Use(p1, 3, InteractionStatus::Supplied);
  test.Use(p1, 8, InteractionStatus::Discarded);
  Check(test.hands.HeldItem(p1) == kEmptyHand && round.Restart() &&
        stations.ReadStation(4, state) && state.processing == ProcessingStage::Idle &&
        stations.ReadStation(7, state) && state.relocation == RelocationStage::Waiting &&
        round.GetHud().score == 0,
        "Discard food and reset steamer, relocation timer and score");
}

// 从地图创建一局游戏，按实际操作核对计时和得分
void CheckKitchenRound(const ReviewLevel& level, ScoringMode mode) {
  KitchenTest test;
  test.map = LoadLevel(level.id);
  auto& round = test.round;
  auto& stations = round.Stations();
  Check(test.map && stations.AddStation(1, StationKind::Supply, Ingredient::Ribs) &&
            stations.AddStation(2, StationKind::Supply, Ingredient::Eggplant) &&
            stations.AddMenuSupply(5) && stations.AddMenuSupply(11) &&
            stations.AddStation(6, StationKind::CuttingBoard) &&
            stations.AddStation(7, StationKind::Stove) && stations.AddStation(9, StationKind::Plating),
        "Create map and food stations");
  Check(round.Start({20, 75, {{"honey-ribs", 8}, {"honey-ribs", 7}},
                     {{2, {"century-cucumber", 9}}, {4, {"garlic-eggplant", 9}}}}, mode),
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

  test.Chop(p1, 11);
  test.Use(p1, 9, InteractionStatus::Plated);
  test.Chop(p2, 5);
  test.PlateAndTake(p2);
  // P1 交烤肉，P2 紧接着交沙拉，两单也能连起来
  const bool streak = mode == ScoringMode::Streak;
  const auto salad = test.Serve(p2);
  Check(salad.points == 30 && salad.playerPoints == PlayerPoints{{14, 16}} && salad.bonus == (streak ? 5 : 0),
        "Serve two-ingredient salad assembled by both players");
  test.Chop(p1, 2);
  test.Use(p1, 7, InteractionStatus::StartedHeating);
  round.Advance(3);
  test.Use(p1, 7, InteractionStatus::Taken);
  test.PlateAndTake(p1);
  const auto eggplant = test.Serve(p1);
  const int total = streak ? 90 : 75;
  Check(eggplant.points == 25 && eggplant.bonus == (streak ? 10 : 0) &&
            round.GetHud().score == total && round.GetHud().bonusTotal == total - 75,
        "Serve chopped and roasted eggplant and check shared score");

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
}

int main() {
  Check_Schedule();
  Check_Alerts();
  Check_Deadline();
  Check_TicketSync();
  CheckStreaks();
  CheckRefill();
  CheckOrders();
  CheckRecipes();
  for (const auto& level : Levels()) {
    CheckRelay(level);
    CheckSteamer(level);
    CheckKitchenRound(level, ScoringMode::Standard);
    CheckKitchenRound(level, ScoringMode::Streak);
    std::cout << level.name << ": relay 23/17 x3 +15 =135; salad 14/16; relocation passed\n";
  }
}
