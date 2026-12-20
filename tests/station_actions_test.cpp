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
    assert(use(two, '6') == "切好了，可以取走");
    assert(event.station == 6 && event.accepted && event.status == InteractionStatus::Chopped);
    assert(use(two, '6') == "已取走");
    assert(hands.HeldItem(two) == cucumber);
    assert(use(two, 'S') == "请先拿到餐盘");
    assert(delivery.status == DeliveryStatus::PlateUnavailable);
    assert(hands.HeldItem(two) == cucumber);
    assert(use(two, '9') == "已装盘");
    assert(event.station == 9 && event.accepted && event.status == InteractionStatus::Plated);
    // Leave P2's plate on 9 while P1 prepares a separate plate on 12.
    assert(use(one, '5') == "已取走");
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(use(one, '6') == "切好了，可以取走");
    assert(use(one, '6') == "已取走");
    assert(use(one, 'P') == "已装盘" && event.station == 12);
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
    assert(use(one, 'S') == "做法不符，餐盘已保留");
    assert(event.station == 10 && !event.accepted);
    assert(hands.HeldItem(one) == plate && round.Stations().GetPlate(plate));
    // P2 先把另一盘放回 B 台，腾出手再拿 A 台的成品。
    assert(use(two, 'P') == "已放回餐盘");
    assert(hands.HeldItem(two) == kEmptyHand);
    if (std::string(level.id) == "island") round.Advance(20);
    assert(use(one, '9') == "已放回餐盘");
    assert(use(one, '5') == "已取走");
    assert(use(one, '6') == "已放好，再按一次切配");
    assert(use(one, '6') == "切好了，可以取走");
    assert(use(one, '6') == "已取走");
    assert(use(one, '9') == "已装盘");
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
    assert(use(one, 'C') == "已取走");
    assert(use(two, '5') == "已取走");
  }
}
