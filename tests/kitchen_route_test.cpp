#include <iomanip>
#include <iostream>
#include <queue>
#include <stdexcept>

#include "Map/stove_route.h"
#include "Player/player_controls.h"
#include "Player/station_actions.h"
namespace {
using namespace kitchen;
struct KitchenRoute {
  ReviewLayout rows;
  std::unique_ptr<KitchenMap> map;
  PlayerControls control;
  PlayerHands hands;
  KitchenRound round;
  double t = 0, first = -1;
  int moved = 0, blocked = 0, walked = 0;
  const int dx[4] = {-1, 1, 0, 0}, dy[4] = {0, 0, 1, -1};
  const Action actions[4] = {Action::Left, Action::Right, Action::Up,
                             Action::Down};
  explicit KitchenRoute(const ReviewLevel& level)
      : rows(level.layout), map(LoadReviewLayout(rows)) {
    if (!map || !round.StartLevel(level) ||
        !RegisterKitchenStations(round.Stations(), rows))
      throw std::runtime_error("start");
    control.Reset(*map, level.solo);
    if (level.solo) {
      control.Set(Player::Two, Action::Interact, true);
      if (!control.TakeRequests().empty()) throw std::runtime_error("P2 active in solo");
    }
  }
  void step(int frames) {
    for (int i = 0; i < frames && round.Status() == RoundStatus::Running; i++) {
      double s = round.Advance(1. / 60);
      t += s;
      StationSnapshot stove{};
      round.Stations().ReadStation(7, stove);
      if (UpdateStove(round.Stations(), *map, rows, control.positions()))
        ++moved;
      else if (stove.relocation == RelocationStage::Due)
        ++blocked;
      control.Advance(*map, (float)s);
    }
  }
  Cell at(int a) {
    auto p = control.positions()[a];
    return {(int)(p.x / kTileSize), (int)(p.y / kTileSize)};
  }
  void walk(int a, int dir) {
    control.Set(Player(a), actions[dir], true);
    step(30);
    control.Set(Player(a), actions[dir], false);
    ++walked;
  }
  // 每走一格重新找路，炉子可能换了位置，另一位厨师也不能穿过。
  int aim(int a, int id) {
    for (int hops = 0; hops < 80; ++hops) {
      struct Route {
        Cell cell;
        int first;
      };
      std::queue<Route> q;
      q.push({at(a), -1});
      bool seen[kReviewHeight][kReviewWidth] = {};
      seen[at(a).y][at(a).x] = true;
      int go = -1;
      bool found = false;
      while (!q.empty() && !found) {
        auto v = q.front();
        q.pop();
        for (int i = 0; i < 4; ++i) {
          Cell p{v.cell.x + dx[i], v.cell.y + dy[i]};
          if (map->StationAt(p) == id) {
            if (v.first == -1) return i;
            go = v.first;
            found = true;
            break;
          }
          if (!map->Walkable(p) || p == at(1 - a) || seen[p.y][p.x]) continue;
          seen[p.y][p.x] = true;
          q.push({p, v.first < 0 ? i : v.first});
        }
      }
      if (go < 0)
        throw std::runtime_error("blocked approaching " + std::to_string(id));
      walk(a, go);
    }
    throw std::runtime_error("no route");
  }
  void use(int a, int id) {
    int dir = aim(a, id);
    Player p = Player(a);
    control.Set(p, actions[dir], true);
    control.Set(p, actions[dir], false);
    auto target = control.Aim(*map, p);
    control.Set(p, Action::Interact, true);
    control.Set(p, Action::Interact, false);
    if (control.TakeRequests().size() != 1) throw std::runtime_error("input");
    StationActionFeedback f{};
    DeliveryResult r{};
    auto msg = InteractAt(round, hands, p, *map, target.approach, target.facing,
                          &f, &r);
    if (!f.accepted || f.station != id)
      throw std::runtime_error(std::to_string(id) + " " + msg);
    if (f.status == InteractionStatus::Supplied && first < 0) first = t;
    if (id == 10) {
      auto h = round.GetHud();
      if (h.playerPoints[0] + h.playerPoints[1] + h.bonusTotal != h.score)
        throw std::runtime_error("sum");
      std::cout << "  serve@" << t << " #" << r.orderId << " +" << r.points
                << "+" << r.bonus;
    }
    // 每次按键留四分之一秒，取料、装盘和出餐都计入耗时。
    step(15);
  }
  void chop(int a) {
    for (int i = 0; i < 3; i++) use(a, 6);
  }
  void cook(int a, int id) {
    use(a, id);
    step(id == 4 ? 240 : 180);
    use(a, id);
  }
  void send(int a) {
    use(a, 9);
    use(a, 9);
    use(a, 10);
  }
  void run(bool night, int coop) {
    // 单人由 P1 做完，双人交替操作，双食材菜由两人各做一份。
    int a = 0, b = coop;
    auto ribs = [&]() {
      use(b, 1);
      cook(b, 7);
      send(b);
    };
    auto pumpkin = [&]() {
      use(b, 3);
      chop(b);
      cook(b, 4);
      send(b);
    };
    auto eggplant = [&]() {
      use(a, 2);
      chop(a);
      cook(a, 7);
      send(a);
    };
    auto cold = [&]() {
      use(a, 11);
      chop(a);
      use(a, 9);
      use(b, 5);
      chop(b);
      send(b);
    };
    auto steam = [&]() {
      use(a, 2);
      chop(a);
      cook(a, 4);
      use(a, 9);
      use(b, 1);
      cook(b, 4);
      send(b);
    };
    if (!night) {
      ribs();
      pumpkin();
      eggplant();
      cold();
      steam();
    } else {
      steam();
      cold();
      ribs();
      eggplant();
      pumpkin();
    }
    auto h = round.GetHud();
    std::cout << "  first=" << first << " walked=" << walked
              << " moved=" << moved << " blocked_frames=" << blocked
              << " total=" << h.playerPoints[0] << "+" << h.playerPoints[1]
              << "+" << h.bonusTotal << "=" << h.score << "\n";
    if (h.playerPoints[0] != (coop ? 62 : 140) ||
        h.playerPoints[1] != (coop ? 78 : 0) ||
        h.bonusTotal != (night ? 5 : 15) ||
        RoundStars(static_cast<int>(h.score)) != 3)
      throw std::runtime_error("five-dish contributions, bonus or stars");
    step(180 * 60);
    if (round.Status() != RoundStatus::Finished ||
        round.GetHud().score != h.score || round.Advance(1) != 0)
      throw std::runtime_error("finish");
    if (!round.Restart()) throw std::runtime_error("restart");
    const auto fresh = round.GetHud();
    if (fresh.score || fresh.bonusTotal || fresh.bestStreak ||
        fresh.playerPoints != PlayerPoints{} || fresh.remainingSeconds != (coop ? 150 : 180) ||
        fresh.orders.size() != 3)
      throw std::runtime_error("round did not reset");
  }
};
}  // namespace
int main() {
  using namespace kitchen;
  std::cout << std::fixed << std::setprecision(2);
  int bad = 0;
  for (auto& l : ReviewLevels())
    for (int c = 0; c < 2; ++c) {
      auto level = l;
      level.solo = c == 0;
      KitchenRoute s(level);
      std::cout << l.id << " " << c + 1 << "P";
      try {
        s.run(std::string(l.id) == "corridors", c);
      } catch (const std::exception& e) {
        std::cout << " FAIL at " << s.t << " " << e.what() << "\n";
        ++bad;
      }
    }
  return bad;
}
