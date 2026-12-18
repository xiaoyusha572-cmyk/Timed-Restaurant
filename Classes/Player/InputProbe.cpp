#include "Player/InputProbe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

#include "Map/stove_route.h"
#include "OrderFlow/kitchen_round.h"
#include "OrderFlow/level_scenes.h"
#include "Player/DualInput.h"
#include "Player/chef_pose.h"
#include "Player/player_interaction.h"
#include "Player/player_motion.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
#include "Player/mac_game_keys.h"
#endif
#include "cocos2d.h"

namespace kitchen {
namespace {
// Scene nodes belong to the board. These handles live only in scene callbacks.
struct ChefView {
  cocos2d::Node* body;
  cocos2d::Node* arrow;
  cocos2d::Node* left_shoe;
  cocos2d::Node* right_shoe;
  cocos2d::Node* target;
};

ChefView MakeChef(cocos2d::Node* board, bool first) {
  using cocos2d::Color4F;
  using cocos2d::DrawNode;
  using cocos2d::Vec2;
  const Color4F ink(0.09f, 0.16f, 0.19f, 1);
  const Color4F coat = first ? Color4F(0.81f, 0.21f, 0.09f, 1)
                             : Color4F(0.04f, 0.34f, 0.63f, 1);
  auto* body = DrawNode::create();
  board->addChild(body);
  body->drawSolidCircle({0, 0}, 9, 0, 28, ink);
  body->drawSolidCircle({0, 0}, 8, 0, 28, coat);
  auto* badge = screen::Text(body, first ? "P1" : "P2", 34, 0, -1,
                             screen::kPaper);
  badge->setScale(0.25f);
  for (float x : {-3.5f, 0.0f, 3.5f}) {
    const Vec2 center(x, x == 0 ? 7 : 6);
    body->drawSolidCircle(center, 3, 0, 16, ink);
  }
  for (float x : {-3.5f, 0.0f, 3.5f}) {
    const Vec2 center(x, x == 0 ? 7 : 6);
    body->drawSolidCircle(center, 2.4f, 0, 16, Color4F::WHITE);
  }
  body->drawSolidRect({-4, 3.5f}, {4, 6}, Color4F::WHITE);
  auto shoe = [body, ink](float x) {
    auto* foot = DrawNode::create();
    foot->drawSolidCircle({x, -7}, 2, 0, 12, ink);
    body->addChild(foot, -1);
    return foot;
  };
  auto* arrow = DrawNode::create();
  body->addChild(arrow);
  const Vec2 outline[] = {{10, 5}, {17, 0}, {10, -5}};
  const Vec2 fill[] = {{11, 3}, {15, 0}, {11, -3}};
  arrow->drawSolidPoly(outline, 3, ink);
  arrow->drawSolidPoly(fill, 3, coat);

  // Separate insets keep both outlines visible on a shared workstation.
  auto* target = DrawNode::create();
  board->addChild(target, -1);
  const float r = first ? 19 : 16;
  for (float sign : {-1.0f, 1.0f}) {
    const float edge = sign * (r - 1);
    target->drawSolidRect({-r, edge - 1}, {r, edge + 1}, coat);
    target->drawSolidRect({edge - 1, -r}, {edge + 1, r}, coat);
  }
  target->setVisible(false);
  return {body, arrow, shoe(-4), shoe(4), target};
}

void UpdateChef(const ChefView& view, const KitchenMap& map,
                PlayerPosition position, Facing facing, float step) {
  view.body->setPosition(position.x, position.y);
  const Cell direction = FacingOffset(facing);
  const float angle = direction.x < 0 ? 180.0f : -90.0f * direction.y;
  view.left_shoe->setPositionY(step);
  view.right_shoe->setPositionY(-step);
  view.body->setRotation(3 * step);
  view.arrow->setRotation(angle - 3 * step);
  const Cell cell = HighlightCell(map, position, facing);
  view.target->setVisible(map.Contains(cell));
  view.target->setPosition((cell.x + 0.5f) * kTileSize,
                           (cell.y + 0.5f) * kTileSize);
}

// Gameplay-only detailing leaves the editor and menu previews unchanged.
void DrawKitchenEdges(cocos2d::Node* board, const KitchenMap& map) {
  using cocos2d::Color4F;
  auto* detail = cocos2d::DrawNode::create();
  board->addChild(detail, -2);
  const Color4F shade(0.07f, 0.17f, 0.18f, 0.26f);
  const Color4F light(1, 1, 1, 0.56f);
  for (int y = 0; y < map.Height(); ++y) {
    for (int x = 0; x < map.Width(); ++x) {
      const Cell cell{x, y};
      if (map.Walkable(cell)) continue;
      const float left = static_cast<float>(x * kTileSize);
      const float bottom = static_cast<float>(y * kTileSize);
      const float right = left + kTileSize;
      const float top = bottom + kTileSize;
      if (map.StationAt(cell)) {
        detail->drawSolidRect({left + 3, top - 5}, {right - 3, top - 3}, light);
        detail->drawSolidRect({left + 3, bottom + 3}, {right - 3, bottom + 6},
                              shade);
      } else {
        detail->drawSolidRect({left, bottom}, {right, bottom + 6}, shade);
        detail->drawSolidRect({left + 1, top - 3}, {right - 1, top - 1}, light);
        for (float pin : {left + 5, right - 5}) {
          detail->drawSolidCircle({pin, top - 7}, 1.3f, 0, 10, shade);
        }
      }
    }
  }
}

constexpr int kSteamerStation = 4;
constexpr int kChopStation = 6;
constexpr int kStoveStation = 7;
constexpr int kWasteStation = 8;
constexpr int kServeStation = 10;

std::string SecondsText(double seconds) {
  return std::to_string(static_cast<int>(std::ceil(seconds))) + "s";
}

void SetText(cocos2d::Label* label, const std::string& text) {
  if (label->getString() != text) label->setString(text);
}

std::string DeliveryFeedback(const DeliveryResult& result) {
  switch (result.status) {
    case DeliveryStatus::Served:
      return "已交付 #" + std::to_string(result.orderId) + " +" +
             std::to_string(result.points) +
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

// 同一份食材换人接手时，手里的编号和加工状态都能看见。
std::string HeldName(const FoodStations& stations, int id) {
  if (id == kEmptyHand) return "空";
  const auto tag = " #" + std::to_string(id);
  if (const auto* plate = stations.GetPlate(id)) {
    const auto* recipe = RecognizeRecipe(*plate);
    return (recipe ? recipe->name : "待组合餐盘") + tag;
  }
  const auto* food = stations.GetIngredient(id);
  if (!food) return "空";
  std::string name = "肉";
  if (food->ingredient == Ingredient::Tomato) name = "番茄";
  if (food->ingredient == Ingredient::Lettuce) name = "生菜";
  for (auto step : food->steps) {
    switch (step) {
      case Step::Chop: name += "·已切"; break;
      case Step::Heat: name += "·已烤"; break;
      case Step::Steam: name += "·已蒸"; break;
    }
  }
  return name + tag;
}

}  // namespace

void AttachInputProbe(cocos2d::Scene* scene, bool show_motion,
                      const ReviewLevel* level, bool trial) {
  using Key = cocos2d::EventKeyboard::KeyCode;
  struct Probe {
    DualInput input;
    PlayerHands hands;
    std::array<WalkCycle, 2> cycles;
    std::array<Facing, 2> facing{{Facing::Right, Facing::Left}};
    std::array<std::string, 2> feedback;
    KitchenRound round;
    bool letters = false;
    int last_key = -1;
    std::array<std::string, 2> last{{"-", "-"}};
    std::array<unsigned, 2> presses{};
  };
  auto probe = std::make_shared<Probe>();
  auto label = show_motion
      ? screen::Text(scene, "P1 / P2", 16, 480, 46, screen::kPaper)
      : cocos2d::Label::createWithTTF("P1 / P2", "fonts/Marker Felt.ttf", 15);
  if (!label) {
    cocos2d::log("Input probe font unavailable");
    return;
  }
  if (!show_motion) {
    label->setPosition(240, 105);
    scene->addChild(label, 10);
  }
  auto display = [probe, label, show_motion]() {
    std::string text;
    for (Player p : {Player::One, Player::Two}) {
      auto i = static_cast<unsigned>(p);
      auto d = probe->input.Movement(p);
      if (show_motion) {
        const int item = probe->hands.HeldItem(p);
        text += "P" + std::to_string(i + 1) + " 手持 " +
                HeldName(probe->round.Stations(), item) + "  " +
                probe->feedback[i] + "\n";
        continue;
      }
      text += "P" + std::to_string(i + 1) + " (" + std::to_string(d.x) + "," +
              std::to_string(d.y) + ") actions " +
              std::to_string(probe->presses[i]) + " last: " + probe->last[i] +
              "\n";
    }
    text += probe->letters ? "P2: I J K L + U" : "P2: Arrows + Right Shift";
    if (show_motion) {
      label->setString(text + "  |  P1: WASD + E  |  Tab 切换 P2 键位");
    } else {
      label->setString(text + " | Tab: switch | key " +
                       std::to_string(probe->last_key));
    }
  };
  std::function<void(Player)> interact;
  std::function<void()> refresh_round;
  std::function<void()> restart_round;
  const auto leave_round = [trial]() {
    auto* director = cocos2d::Director::getInstance();
    if (trial) director->popScene();
    else director->replaceScene(CreateLevelMenu());
  };
  if (show_motion) {
    const ReviewLevel& selected = level ? *level : ReviewLevels().front();
    std::shared_ptr<KitchenMap> map = LoadReviewLayout(selected.layout);
    if (!map) {
      label->setString("关卡加载失败");
      return;
    }
    const bool has_steamer = FindMarker(selected.layout, '4').x >= 0;
    if (!probe->round.Start(KitchenOrders(has_steamer), ScoringMode::Streak)) return;
    auto& stations = probe->round.Stations();
    if (has_steamer) stations.AddStation(kSteamerStation, StationKind::Steamer);
    stations.AddStation(kWasteStation, StationKind::WasteBin);
    stations.AddStation(1, StationKind::Supply, Ingredient::Meat);
    stations.AddStation(2, StationKind::Supply, Ingredient::Tomato);
    stations.AddStation(3, StationKind::Supply, Ingredient::Lettuce);
    stations.AddStation(kChopStation, StationKind::CuttingBoard);
    stations.AddStation(kStoveStation, StationKind::Stove);
    stations.AddStation(9, StationKind::Plating);
    auto rows = std::make_shared<ReviewLayout>(selected.layout);
    if (FindMarker(*rows, 'T').x >= 0) {
      stations.EnableRelocation(kStoveStation, 12.0);
    }
    auto* board = cocos2d::Node::create();
    board->setPosition(48, 120);
    board->setScale(1.8f);
    scene->addChild(board);
    // 绘图和碰撞共用所选关卡的格子，仍按 A 的 40 点格宽计算位置。
    auto* floor = cocos2d::Node::create();
    floor->setPosition(board->getPosition());
    scene->addChild(floor, -1);
    auto* edges = cocos2d::Node::create();
    board->addChild(edges, -2);
    auto redraw = [floor, edges, rows, map, board]() {
      floor->removeAllChildren();
      edges->removeAllChildren();
      auto layout = *rows;
      const Cell target = FindMarker(layout, 'T');
      if (target.x >= 0) layout[kReviewHeight - 1 - target.y][target.x] = '.';
      const float tile = kTileSize * board->getScale();
      screen::DrawLayout(floor, layout, tile, false);
      DrawKitchenEdges(edges, *map);
      if (target.x < 0) return;
      screen::Text(floor, "炉位", 16, (target.x + 0.5f) * tile,
                   (target.y + 0.5f) * tile, screen::kInk);
    };
    redraw();
    const std::array<ChefView, 2> markers{{MakeChef(board, true),
                                          MakeChef(board, false)}};
    auto place_players = [markers, map, probe]() {
      probe->cycles = {};
      for (unsigned i = 0; i < markers.size(); ++i) {
        const auto spawn = map->Spawn(i);
        UpdateChef(markers[i], *map,
                   {(spawn.x + 0.5f) * kTileSize, (spawn.y + 0.5f) * kTileSize},
                   probe->facing[i], 0);
      }
    };
    place_players();

    screen::Text(scene, screen::LevelTitle(selected), 23, 48, 684, screen::kGold, 0);
    auto* header = screen::Text(scene, " ", 21, 898, 684, screen::kPaper, 1);
    auto* left_orders = screen::Text(scene, " ", 17, 48, 659, screen::kPaper, 0);
    auto* right_orders = screen::Text(scene, " ", 17, 340, 659, screen::kPaper, 0);
    std::string guide = "烤肉  加热 3 秒    /    烤番茄  先切再烤";
    if (has_steamer) guide += "    /    蒸番茄  先切再蒸 4 秒";
    guide += "    /    沙拉  番茄和生菜切好后装入同一盘";
    screen::Text(scene, guide, 16, 480, 570, screen::kMint);
    auto* stove_status = screen::Text(scene, " ", 16, 48, 100, screen::kGold, 0);
    auto* steam_status = screen::Text(scene, " ", 16, 292, 100, screen::kGold, 0);
    screen::Text(scene, trial ? "P  暂停或继续     R  重新开始游戏     Esc  返回编辑"
                              : "P  暂停或继续     R  重新开始游戏     Esc  返回选关",
                 15, 912, 100, screen::kMint, 1);
    auto* streak = screen::Text(scene, " ", 17, 450, 684, screen::kGold);
    auto* served = screen::Text(scene, " ", 16, 900, 625, screen::kMint, 1);
    left_orders->setAnchorPoint({0, 1});
    right_orders->setAnchorPoint({0, 1});
    auto* panel = cocos2d::LayerColor::create({9, 28, 27, 195});
    scene->addChild(panel, 30);
    screen::Panel(panel, 205, 210, 550, 300, screen::kPaper);
    auto* title = screen::Text(panel, " ", 34, 480, 449, screen::kInk);
    auto* points = screen::Text(panel, " ", 21, 480, 391, screen::kInk);
    auto* details = screen::Text(panel, " ", 17, 480, 345, screen::kInk);
    refresh_round = [probe, header, left_orders, right_orders, stove_status, steam_status,
                     streak, served, panel, title, points, details]() {
      const auto hud = probe->round.GetHud();
      SetText(header, "剩余 " + SecondsText(hud.remainingSeconds) +
                      "   得分 " + std::to_string(hud.score) + "/" +
                      std::to_string(hud.targetScore));
      SetText(streak, hud.streak == 0 ? "20 秒内连续出餐可获奖励" :
          "连单 × " + std::to_string(hud.streak) + "    还剩 " +
          SecondsText(hud.streakSeconds));

      std::array<std::string, 2> columns;
      unsigned count = 0;
      unsigned completed = 0;
      unsigned expired = 0;
      for (const auto& order : hud.orders) {
        if (order.status == OrderStatus::Served) ++completed;
        if (order.status == OrderStatus::Expired) ++expired;
        if (order.status != OrderStatus::Active) continue;
        auto& column = columns[count++ % columns.size()];
        if (!column.empty()) column += '\n';
        column += "#" + std::to_string(order.id) + "  " + order.recipe.name +
                  "  " + SecondsText(order.remainingSeconds);
      }
      SetText(left_orders, count == 0 ? "暂无待交订单" : columns[0]);
      SetText(right_orders, columns[1]);
      const std::string totals = "交付 " + std::to_string(completed) +
                                 " 单   超时 " + std::to_string(expired) + " 单";
      SetText(served, totals + "\n奖励 +" + std::to_string(hud.bonusTotal));

      // 遮罩出现时，订单、玩家和炉子都停在同一帧。
      panel->setVisible(hud.status != RoundStatus::Running);
      if (panel->isVisible()) {
        const bool paused = hud.status == RoundStatus::Paused;
        SetText(title, paused ? "已暂停    P 继续" : (hud.targetReached ? "目标达成" : "本局未达标"));
        SetText(points, "得分 " + std::to_string(hud.score) + " / " +
                        std::to_string(hud.targetScore) + "    其中连单奖励 +" +
                        std::to_string(hud.bonusTotal));
        SetText(details, totals + "    最高连续 " + std::to_string(hud.bestStreak) + " 单");
      }

      StationSnapshot steam{};
      if (probe->round.Stations().ReadStation(kSteamerStation, steam)) {
        if (steam.processing == ProcessingStage::Steaming) {
          SetText(steam_status, "蒸制中 " +
              std::to_string(static_cast<int>(steam.progress * 100.0)) + "%");
        } else {
          SetText(steam_status, steam.processing == ProcessingStage::Ready
              ? "已蒸好，可以取出" : "蒸锅空闲");
        }
      }
      StationSnapshot stove{};
      if (!probe->round.Stations().ReadStation(kStoveStation, stove)) return;
      switch (stove.processing) {
        case ProcessingStage::Heating:
          SetText(stove_status, "炉子加热中 " +
              std::to_string(static_cast<int>(stove.progress * 100.0)) + "%");
          break;
        case ProcessingStage::Ready: SetText(stove_status, "炉子已熟，可以取出"); break;
        case ProcessingStage::Burned: SetText(stove_status, "已烧焦，空手交互清理"); break;
        default: SetText(stove_status, "炉子空闲"); break;
      }
    };
    restart_round = [probe, place_players, rows, map, selected, redraw]() {
      if (!probe->round.Restart()) return;
      *rows = selected.layout;
      *map = *LoadReviewLayout(*rows);
      redraw();
      probe->hands.Reset();
      probe->input.Clear();
      probe->input.SetPaused(false);
      probe->facing = {{Facing::Right, Facing::Left}};
      probe->feedback = {};
      place_players();
    };

    screen::Button(panel, "重新开始游戏  R", 360, 269, 206, screen::kGold,
                   [restart_round, refresh_round, display]() {
      restart_round();
      refresh_round();
      display();
    });
    screen::Button(panel, trial ? "返回编辑  Esc" : "返回选关  Esc",
                   600, 269, 206, screen::kMint, leave_round);

    interact = [probe, markers, map](Player player) {
      const auto index = static_cast<unsigned>(player);
      const auto position = markers[index].body->getPosition();
      const Cell cell =
          InteractionCell(*map, {position.x, position.y}, probe->facing[index]);
      auto handler = [probe,
                      index](const StationRequest& request) -> StationReply {
        if (request.station_id == kServeStation) {
          const auto result = probe->round.SubmitHeldPlate(
              static_cast<unsigned>(request.player), request.held_item_id);
          probe->feedback[index] = DeliveryFeedback(result);
          return result.status == DeliveryStatus::Served
                     ? StationReply{true, kEmptyHand}
                     : StationReply{false, request.held_item_id};
        }
        const auto result = probe->round.Stations().TryInteract(
            {static_cast<unsigned>(request.player), request.station_id,
             request.held_item_id});
        const char* feedback = "当前无法操作";
        switch (result.status) {
          case InteractionStatus::PlacedForChopping:
            feedback = "已放好，再按一次切配";
            break;
          case InteractionStatus::Chopped:
            feedback = "切好了，可以取走";
            break;
          case InteractionStatus::StartedHeating:
            feedback = "加热 3 秒熟，6 秒烧焦";
            break;
          case InteractionStatus::StillHeating:
            feedback = "还在加热";
            break;
          case InteractionStatus::StartedSteaming:
            feedback = "开始蒸制，4 秒后取出";
            break;
          case InteractionStatus::StillSteaming:
            feedback = "还没蒸好";
            break;
          case InteractionStatus::StationMoving:
            feedback = "工位移动中，稍后再试";
            break;
          case InteractionStatus::InvalidItem:
            feedback = "这件物品不能在这里加工";
            break;
          case InteractionStatus::StationEmpty:
            feedback = "工位为空";
            break;
          case InteractionStatus::StationOccupied:
            feedback = "工位已占用";
            break;
          case InteractionStatus::Discarded:
            feedback = request.station_id == kWasteStation
                ? "已丢弃手里的物品" : "已清理烧焦的食材";
            break;
          case InteractionStatus::Taken:
          case InteractionStatus::Supplied:
            feedback = "已取走";
            break;
          case InteractionStatus::Plated:
            feedback = "已装盘";
            break;
          case InteractionStatus::PlatePlaced:
            feedback = "已放回餐盘";
            break;
          default:
            break;
        }
        probe->feedback[index] = feedback;
        return {result.Accepted(), result.heldItem};
      };
      const auto outcome = probe->hands.Interact(player, *map, cell,
                                                 probe->facing[index], handler);
      if (outcome == InteractionOutcome::kNoStation) {
        probe->feedback[index] = "前方没有工位";
      }
    };
    auto* trace = std::getenv("KITCHEN_TRACE_LEFT")
                      ? screen::Text(scene, " ", 15, 470, 100, screen::kGold)
                      : nullptr;
    scene->schedule(
        [probe, markers, map, refresh_round, trace, rows, redraw](float seconds) {
          const double effective_seconds = probe->round.Advance(seconds);
          if (effective_seconds > 0) {
            std::array<PlayerPosition, 2> players{};
            for (unsigned i = 0; i < players.size(); ++i) {
              const auto pos = markers[i].body->getPosition();
              players[i] = {pos.x, pos.y};
            }
            if (UpdateStove(probe->round.Stations(), *map, *rows, players))
              redraw();
          }
          for (unsigned i = 0; i < markers.size(); ++i) {
            if (effective_seconds <= 0) break;
            const auto* marker = markers[i].body;
            const PlayerPosition before{marker->getPositionX(),
                                        marker->getPositionY()};
            auto position = MoveOnMap(
                *map, before,
                probe->input.Movement(static_cast<Player>(i)),
                static_cast<float>(effective_seconds));
            if (trace && i == 0) {
              const auto move = probe->input.Movement(Player::One);
              const char* state = move.x >= 0 ? "无左移输入"
                                  : position.x < before.x ? "向左移动"
                                                         : "左侧受阻";
              SetText(trace, std::string(state) + "  x=" +
                                 std::to_string(std::lround(position.x)) +
                                 " y=" + std::to_string(std::lround(position.y)));
            }
            UpdateChef(markers[i], *map, position, probe->facing[i],
                       probe->cycles[i].Step(before, position));
          }
          probe->input.SetPaused(probe->round.Status() != RoundStatus::Running);
          refresh_round();
        },
        "kitchen_round");
    refresh_round();
  }
  auto set = [probe, display, interact, show_motion, refresh_round,
              restart_round, leave_round](Key key, bool down) {
    if (show_motion && !down && key == Key::KEY_ESCAPE) {
      leave_round();
      return;
    }
    if (show_motion && !down && (key == Key::KEY_P || key == Key::KEY_R)) {
      if (key == Key::KEY_P) {
        probe->round.TogglePause();
        probe->input.SetPaused(probe->round.Status() != RoundStatus::Running);
      } else {
        restart_round();
      }
      refresh_round();
      display();
      return;
    }
    if (show_motion && probe->round.Status() != RoundStatus::Running) return;
    probe->last_key = static_cast<int>(key);
    if (key == Key::KEY_TAB && down) {
      probe->letters = !probe->letters;
      probe->input.Clear();
      display();
      return;
    }
    if (probe->letters) {
      switch (key) {
        case Key::KEY_I:
          key = Key::KEY_UP_ARROW;
          break;
        case Key::KEY_K:
          key = Key::KEY_DOWN_ARROW;
          break;
        case Key::KEY_J:
          key = Key::KEY_LEFT_ARROW;
          break;
        case Key::KEY_L:
          key = Key::KEY_RIGHT_ARROW;
          break;
        case Key::KEY_U:
          key = Key::KEY_RIGHT_SHIFT;
          break;
        case Key::KEY_UP_ARROW:
        case Key::KEY_DOWN_ARROW:
        case Key::KEY_LEFT_ARROW:
        case Key::KEY_RIGHT_ARROW:
        case Key::KEY_RIGHT_SHIFT:
          display();
          return;
        default:
          break;
      }
    }
    struct Binding {
      Key key;
      Player player;
      Action action;
    };
    static const Binding bindings[] = {
        {Key::KEY_A, Player::One, Action::Left},
        {Key::KEY_D, Player::One, Action::Right},
        {Key::KEY_W, Player::One, Action::Up},
        {Key::KEY_S, Player::One, Action::Down},
        {Key::KEY_E, Player::One, Action::Interact},
        {Key::KEY_LEFT_ARROW, Player::Two, Action::Left},
        {Key::KEY_RIGHT_ARROW, Player::Two, Action::Right},
        {Key::KEY_UP_ARROW, Player::Two, Action::Up},
        {Key::KEY_DOWN_ARROW, Player::Two, Action::Down},
        {Key::KEY_RIGHT_SHIFT, Player::Two, Action::Interact}};
    for (const auto& b : bindings) {
      if (b.key != key) continue;
      static const char* names[] = {"Left", "Right", "Up", "Down", "Interact"};
      if (down)
        probe->last[static_cast<unsigned>(b.player)] =
            names[static_cast<unsigned>(b.action)];
      probe->input.Set(b.player, b.action, down);
      if (down && b.action != Action::Interact) {
        constexpr Facing kFacingByAction[] = {Facing::Left, Facing::Right,
                                              Facing::Up, Facing::Down};
        probe->facing[static_cast<unsigned>(b.player)] =
            kFacingByAction[static_cast<unsigned>(b.action)];
      }
      for (auto p : probe->input.TakeRequests()) {
        ++probe->presses[static_cast<unsigned>(p)];
        if (interact) interact(p);
      }
      if (refresh_round) refresh_round();
      break;
    }
    display();
  };
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
  if (show_motion) {
    InstallGameKeys(scene, set, [probe]() { probe->input.Clear(); });
  }
#endif
  auto keys = cocos2d::EventListenerKeyboard::create();
  keys->onKeyPressed = [set](Key k, cocos2d::Event*) { set(k, true); };
  keys->onKeyReleased = [set](Key k, cocos2d::Event*) { set(k, false); };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys,
                                                                      scene);
  display();
}
}  // namespace kitchen
