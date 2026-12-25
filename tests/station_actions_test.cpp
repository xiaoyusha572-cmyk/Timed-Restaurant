#include "Player/station_actions.h"

#include <cassert>

int main() {
  using namespace kitchen;
  for (const auto& level : ReviewLevels()) {
    auto map = LoadReviewLayout(level.layout);
    KitchenRound round;
    assert(map && round.Start(KitchenOrders(level)));
    assert(RegisterKitchenStations(round.Stations(), level.layout));
    PlayerHands hands;
    const auto one = Player::One;
    const auto two = Player::Two;
    StationActionFeedback event;
    DeliveryResult delivery{};
    auto use = [&](Player player, char marker) {
      const Cell target = FindMarker(level.layout, marker);
      const bool top = target.y == kReviewHeight - 1;
      const Cell cell{target.x, target.y + (top ? -1 : 1)};
      assert(map->Walkable(cell));
      return InteractAt(round, hands, player, *map, cell,
                        top ? Facing::Up : Facing::Down, &event, &delivery);
    };
    const auto& stations = round.Stations();
    assert(ActionHint(stations, 0, 0).empty());
    assert(ActionHint(stations, 11, 0) == "取黄瓜");
    assert(ActionHint(stations, 10, 0) == "请先拿盘");
    assert(use(one, 'C') == "已取走");
    assert(event.station == 11 && event.accepted &&
           event.status == InteractionStatus::Supplied);
    assert(use(two, '5') == "已取走");
    const auto cucumber = hands.HeldItem(one);
    const auto egg = hands.HeldItem(two);
    assert(cucumber != egg && egg && cucumber);
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(ActionHint(stations, 6, 0) == "切配");
    assert(ActionHint(stations, 6, egg) == "工位已占用");
    assert(use(two, '6') == "工位已占用");
    assert(event.station == 6 && !event.accepted &&
           event.status == InteractionStatus::StationOccupied);
    assert(hands.HeldItem(two) == egg && hands.HeldItem(one) == kEmptyHand);
    assert(use(two, '8') == "已丢弃手里的物品");
    assert(use(two, '6') == "好刀工！");
    assert(event.station == 6 && event.accepted && event.status == InteractionStatus::Chopped);
    assert(use(two, '6') == "已取走");
    assert(hands.HeldItem(two) == cucumber);
    assert(use(two, 'S') == "请先拿到餐盘");
    assert(delivery.status == DeliveryStatus::PlateUnavailable);
    assert(hands.HeldItem(two) == cucumber);
    assert(use(two, '9') == "已装盘");
    assert(ActionHint(stations, 9, 0) == "取盘 · 缺皮蛋 → 切");
    assert(event.station == 9 && event.accepted && event.status == InteractionStatus::Plated);
    // Leave P2's plate on 9 while P1 prepares a separate plate on 12.
    assert(use(one, '5') == "已取走");
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(use(one, '6') == "好刀工！");
    assert(use(one, '6') == "已取走");
    assert(use(one, 'P') == "已装盘" && event.station == 12);
    assert(ActionHint(stations, 12, 0) == "取盘 · 缺黄瓜 → 切");
    assert(use(two, 'P') == "已取走");
    const int other = hands.HeldItem(two);
    assert(use(two, '9') == "工位已占用");
    assert(hands.HeldItem(two) == other);
    assert(!event.accepted && event.station == 9);
    // Try the reverse direction, then return both plates to the original setup.
    assert(use(two, 'P') == "已放回餐盘");
    assert(hands.HeldItem(two) == kEmptyHand);
    assert(use(one, '9') == "已取走");
    const int first = hands.HeldItem(one);
    assert(first != kEmptyHand && first != other);
    assert(use(one, 'P') == "工位已占用");
    assert(!event.accepted && event.station == 12);
    assert(hands.HeldItem(one) == first);
    assert(use(one, '9') == "已放回餐盘");
    assert(use(two, '9') == "已取走" && hands.HeldItem(two) == first);
    assert(use(two, '9') == "已放回餐盘");
    assert(use(two, 'P') == "已取走" && hands.HeldItem(two) == other);
    assert(use(one, '9') == "已取走");
    const int plate = hands.HeldItem(one);
    assert(plate == first && other && plate != other);
    const auto* a = stations.GetPlate(plate);
    const auto* b = stations.GetPlate(other);
    assert(a && b && a->size() == 1 && b->size() == 1);
    assert(a->front().ingredient == Ingredient::Cucumber);
    assert(b->front().ingredient == Ingredient::CenturyEgg);
    assert(a->front().contributions.platedBy == 1);
    assert(b->front().contributions.platedBy == 0);
    assert(HeldName(stations, plate).find("黄瓜已装盘 · 缺皮蛋 → 切") == 0);
    assert(use(one, 'S') == "还缺皮蛋 → 切，餐盘已保留");
    assert(round.GetHud().score == 0 && delivery.status == DeliveryStatus::InvalidRecipe);
    assert(event.station == 10 && !event.accepted);
    assert(hands.HeldItem(one) == plate && round.Stations().GetPlate(plate));
    // P2 先把另一盘放回 B 台，腾出手再拿 A 台的成品。
    assert(use(two, 'P') == "已放回餐盘");
    assert(hands.HeldItem(two) == kEmptyHand);
    // 岛台的首单到期腾出空位后，补入凉菜。
    if (std::string(level.id) == "island") round.Advance(65);
    assert(use(one, '9') == "已放回餐盘");
    assert(use(one, '5') == "已取走");
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(use(one, '6') == "好刀工！");
    assert(use(one, '6') == "已取走");
    assert(use(one, '9') == "已装盘");
    assert(ActionHint(stations, 9, 0) == "取盘 · 皮蛋拌黄瓜");
    assert(use(two, '9') == "已取走");
    assert(hands.HeldItem(two) == plate);
    assert(HeldName(round.Stations(), plate).find("皮蛋拌黄瓜") == 0);
    assert(use(two, 'S').find("接力完成") == 0);
    assert(delivery.status == DeliveryStatus::Served && delivery.points == 30);
    assert(hands.HeldItem(two) == kEmptyHand && !round.Stations().GetPlate(plate));
    assert(stations.GetPlate(other) && round.GetHud().score == 30);
    assert((round.GetHud().playerPoints == PlayerPoints{{14, 16}}));
    assert(round.Restart());
    hands.Reset();
    assert(use(one, '2') == "已取走");
    const auto eggplant = hands.HeldItem(one);
    assert(ActionHint(stations, 4, eggplant) == "先到砧板切配");
    assert(use(one, '4') == "请先到砧板切配");
    assert(!event.accepted && event.status == InteractionStatus::NeedsChopping);
    assert(use(one, '7') == "请先到砧板切配");
    assert(hands.HeldItem(one) == eggplant);
    assert(use(one, 'P') == "已暂放生料，空手可取");
    assert(event.accepted && hands.HeldItem(one) == kEmptyHand);
    assert(!stations.GetPlate(eggplant) &&
           stations.GetIngredient(eggplant)->contributions.platedBy == kNoContributor);
    assert(ActionHint(stations, 12, kEmptyHand) == "取回生料");
    assert(use(one, '5') == "已取走");
    assert(use(one, 'P') == "工位已占用");
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(use(one, '6') == "好刀工！");
    assert(use(one, '6') == "已取走");
    assert(use(one, 'P') == "工位已占用");
    assert(use(one, '4') == "这件物品不能在这里加工");
    assert(use(one, '9') == "已装盘");
    assert(use(two, 'P') == "已取走" && hands.HeldItem(two) == eggplant);
    assert(use(one, 'P') == "工位为空");
    assert(use(two, '3') == "请先放下手里的物品");
    assert(hands.HeldItem(two) == eggplant);
    assert(use(two, '2') == "已放回原料" && hands.HeldItem(two) == kEmptyHand);
    assert(!stations.GetIngredient(eggplant));
    assert(use(two, '3') == "已取走");
    assert(use(two, '7') == "这件物品不能在这里加工");
    assert(use(two, '4') == "请先到砧板切配");
    assert(use(two, '3') == "已放回原料");
    assert(use(one, '1') == "已取走");
    const auto ribs = hands.HeldItem(one);
    assert(use(one, '7') == "加热 3 秒熟，6 秒烧焦");
    round.Advance(6.0);
    assert(ActionHint(stations, 7, kEmptyHand) == "取出焦食");
    assert(use(two, '7') == "已取出焦食，请丢进垃圾桶");
    assert(event.accepted && event.status == InteractionStatus::TakenBurned);
    assert(hands.HeldItem(two) == ribs && HeldName(stations, ribs).find("已烧焦") != std::string::npos);
    assert(use(two, 'P') == "焦食请丢进垃圾桶");
    assert(use(two, '8') == "已丢弃手里的物品");
    assert(event.accepted && event.station == 8 && event.status == InteractionStatus::Discarded);
    assert(hands.HeldItem(two) == kEmptyHand && !stations.GetIngredient(ribs));
    const auto afterBin = round.GetHud();
    assert(afterBin.score == 0 && afterBin.playerPoints == PlayerPoints{} &&
           afterBin.bonusTotal == 0 && afterBin.streak == 0);

    // P1 暂放生排骨，P2 全程加工并出餐，暂放不分走 P2 的分。
    assert(use(one, '1') == "已取走");
    assert(use(one, 'P') == "已暂放生料，空手可取");
    assert(use(two, 'P') == "已取走");
    assert(use(two, '7') == "加热 3 秒熟，6 秒烧焦");
    round.Advance(3);
    assert(use(two, '7') == "已取走");
    assert(use(two, 'P') == "已装盘");
    assert(use(two, 'P') == "已取走");
    assert(use(two, 'S').find("已交付") == 0);
    assert((round.GetHud().playerPoints == PlayerPoints{{0, 20}}));
    assert(round.GetHud().score == 20 && round.GetHud().streak == 0);

    // 两张图都用实际工位逐菜走一遍。换人出餐只转移最后的 2 分。
    for (const auto& recipe : Recipes()) {
      for (Player cook : {one, two}) {
        hands.Reset();
        assert(round.Start({150, 75, {{recipe.id, 90}}, {}}, ScoringMode::Streak));
        const Player server = cook == one ? two : one;
        for (const auto& part : recipe.ingredients) {
          const char supply = part.ingredient == Ingredient::Ribs ? '1' :
              part.ingredient == Ingredient::Eggplant ? '2' :
              part.ingredient == Ingredient::Kabocha ? '3' :
              part.ingredient == Ingredient::CenturyEgg ? '5' : 'C';
          assert(use(cook, supply) == "已取走");
          for (auto step : part.steps) {
            const char station = step == Step::Chop ? '6' : step == Step::Heat ? '7' : '4';
            use(cook, station);
            assert(event.accepted);
            if (step == Step::Chop) {
              use(cook, station);
              assert(event.status == InteractionStatus::Chopped);
            } else {
              round.Advance(step == Step::Heat ? 3 : 4);
            }
            assert(use(cook, station) == "已取走");
          }
          assert(use(cook, '9') == "已装盘");
        }
        assert(use(server, '9') == "已取走");
        const auto dish = hands.HeldItem(server);
        assert(use(server, 'S').find("接力完成") == 0);
        assert(!stations.GetPlate(dish) && delivery.points == recipe.points);
        assert(delivery.playerPoints[static_cast<unsigned>(cook)] == recipe.points - 2);
        assert(delivery.playerPoints[static_cast<unsigned>(server)] == 2);
        assert(use(server, 'S') == "请先拿到餐盘");
        assert(round.GetHud().score == recipe.points && round.GetHud().bonusTotal == 0);
      }
    }
  }
}
