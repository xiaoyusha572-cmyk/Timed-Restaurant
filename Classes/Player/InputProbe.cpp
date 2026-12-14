#include "Player/InputProbe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <string>

#include "OrderFlow/kitchen_round.h"
#include "OrderFlow/level_scenes.h"
#include "Player/DualInput.h"
#include "Player/player_interaction.h"
#include "Player/player_motion.h"
#include "cocos2d.h"

namespace kitchen {
namespace {
constexpr int kChopStation = 6;
constexpr int kStoveStation = 7;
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
             std::to_string(result.points);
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
}  // namespace

void AttachInputProbe(cocos2d::Scene* scene, bool show_motion,
                      const ReviewLevel* level, bool trial) {
  using Key = cocos2d::EventKeyboard::KeyCode;
  struct Probe {
    DualInput input;
    PlayerHands hands;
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
      ? screen::Text(scene, "P1 / P2", 16, 480, 79, screen::kPaper)
      : cocos2d::Label::createWithTTF("P1 / P2", "fonts/Marker Felt.ttf", 15);
  if (!label) {
    cocos2d::log("Input probe font unavailable");
    return;
  }
  if (!show_motion) {
    label->setPosition(240, 105);
    scene->addChild(label, 10);
  }
  std::function<void(Player)> interact;
  std::function<void()> refresh_round;
  std::function<void()> restart_round;
  if (show_motion) {
    // 开局有三道菜，随后按局内时间加单。暂停时出单时间也停住。
    const RoundConfig config{
        150.0, 75,
        {{"grilled-meat", 70.0}, {"roasted-tomato", 95.0},
         {"garden-salad", 100.0}},
        {{35.0, {"grilled-meat", 65.0}},
         {55.0, {"roasted-tomato", 75.0}},
         {75.0, {"garden-salad", 70.0}}}};
    if (!probe->round.Start(config)) return;

    const ReviewLevel& selected = level ? *level : ReviewLevels().front();
    std::shared_ptr<KitchenMap> map = LoadReviewLayout(selected.layout);
    if (!map) {
      label->setString("关卡加载失败");
      return;
    }
    auto& stations = probe->round.Stations();
    stations.AddStation(1, StationKind::Supply, Ingredient::Meat);
    stations.AddStation(2, StationKind::Supply, Ingredient::Tomato);
    stations.AddStation(3, StationKind::Supply, Ingredient::Lettuce);
    stations.AddStation(kChopStation, StationKind::CuttingBoard);
    stations.AddStation(kStoveStation, StationKind::Stove);
    stations.AddStation(9, StationKind::Plating);
    auto* board = cocos2d::Node::create();
    board->setPosition(48, 120);
    board->setScale(1.8f);
    scene->addChild(board);
    // 绘图和碰撞共用所选关卡的格子，仍按 A 的 40 点格宽计算位置。
    auto* floor = cocos2d::Node::create();
    floor->setPosition(board->getPosition());
    scene->addChild(floor, -1);
    screen::DrawLayout(floor, selected.layout, kTileSize * board->getScale(), false);
    std::array<cocos2d::Label*, 2> markers{};
    for (unsigned i = 0; i < markers.size(); ++i) {
      auto* marker = screen::Text(board, i == 0 ? "P1" : "P2", 11, 0, 0, screen::kPaper);
      const auto size = marker->getContentSize();
      auto* disc = cocos2d::DrawNode::create();
      const cocos2d::Color4F color = i == 0 ? cocos2d::Color4F(0.72f, 0.22f, 0.12f, 1)
                                           : cocos2d::Color4F(0.11f, 0.36f, 0.56f, 1);
      disc->drawSolidCircle({size.width / 2, size.height / 2}, kFootRadius, 0, 24, color);
      marker->addChild(disc, -1);
      markers[i] = marker;
    }
    auto place_players = [markers, map]() {
      for (unsigned i = 0; i < markers.size(); ++i) {
        const auto spawn = map->Spawn(i);
        markers[i]->setPosition((spawn.x + 0.5f) * kTileSize,
                                (spawn.y + 0.5f) * kTileSize);
      }
    };
    place_players();

    screen::Text(scene, screen::LevelTitle(selected), 23, 48, 684, screen::kGold, 0);
    auto* header = screen::Text(scene, " ", 21, 898, 684, screen::kPaper, 1);
    auto* left_orders = screen::Text(scene, " ", 17, 48, 625, screen::kPaper, 0);
    auto* right_orders = screen::Text(scene, " ", 17, 490, 625, screen::kPaper, 0);
    screen::Text(scene, "烤肉  加热     /     烤番茄  先切再加热     /     沙拉  番茄和生菜分别切好后装入同一盘",
                 16, 480, 570, screen::kMint);
    auto* stove_status = screen::Text(scene, " ", 16, 48, 100, screen::kGold, 0);
    screen::Text(scene, trial ? "P  暂停或继续       R  重开       Esc  返回编辑"
                              : "P  暂停或继续       R  重开       Esc  返回选关",
                 15, 912, 100, screen::kMint, 1);
    label->setPosition(480, 46);
    refresh_round = [probe, header, left_orders, right_orders, stove_status]() {
      const auto hud = probe->round.GetHud();
      std::string heading = "剩余 " + SecondsText(hud.remainingSeconds) +
                             "   得分 " + std::to_string(hud.score) + "/" +
                            std::to_string(hud.targetScore);
      if (hud.status == RoundStatus::Paused) heading += "   暂停中";
      if (hud.status == RoundStatus::Finished) {
        heading += hud.targetReached ? "   已达标" : "   本局结束";
      }
      SetText(header, heading);

      std::array<std::string, 2> columns;
      unsigned count = 0;
      for (const auto& order : hud.orders) {
        if (order.status != OrderStatus::Active) continue;
        auto& column = columns[count++ % columns.size()];
        if (!column.empty()) column += '\n';
        column += "#" + std::to_string(order.id) + "  " + order.recipe.name +
                  "  " + SecondsText(order.remainingSeconds);
      }
      SetText(left_orders, count == 0 ? "暂无待交订单" : columns[0]);
      SetText(right_orders, columns[1]);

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
    restart_round = [probe, place_players]() {
      if (!probe->round.Restart()) return;
      probe->hands.Reset();
      probe->input.Clear();
      probe->input.SetPaused(false);
      probe->facing = {{Facing::Right, Facing::Left}};
      probe->feedback = {};
      place_players();
    };

    interact = [probe, markers, map](Player player) {
      const auto index = static_cast<unsigned>(player);
      const auto position = markers[index]->getPosition();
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
          case InteractionStatus::StationEmpty:
            feedback = "工位为空";
            break;
          case InteractionStatus::StationOccupied:
            feedback = "工位已占用";
            break;
          case InteractionStatus::Discarded:
            feedback = "已清理烧焦的食材";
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
    scene->schedule(
        [probe, markers, map, refresh_round](float seconds) {
          const double effective_seconds = probe->round.Advance(seconds);
          for (unsigned i = 0; i < markers.size(); ++i) {
            auto marker = markers[i];
            auto position = MoveOnMap(
                *map, {marker->getPositionX(), marker->getPositionY()},
                probe->input.Movement(static_cast<Player>(i)),
                static_cast<float>(effective_seconds));
            marker->setPosition(position.x, position.y);
          }
          probe->input.SetPaused(probe->round.Status() != RoundStatus::Running);
          refresh_round();
        },
        "stage_two_motion");
    refresh_round();
  }
  auto display = [probe, label, show_motion]() {
    std::string text;
    for (Player p : {Player::One, Player::Two}) {
      auto i = static_cast<unsigned>(p);
      auto d = probe->input.Movement(p);
      if (show_motion) {
        const int item = probe->hands.HeldItem(p);
        text += "P" + std::to_string(i + 1) + " 手持 " +
                (item == kEmptyHand ? "空" : std::to_string(item)) + "  " +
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
  auto set = [probe, display, interact, show_motion, refresh_round,
              restart_round, trial](Key key, bool down) {
    if (show_motion && !down && key == Key::KEY_ESCAPE) {
      auto* director = cocos2d::Director::getInstance();
      if (trial) director->popScene();
      else director->replaceScene(CreateLevelMenu());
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
  auto keys = cocos2d::EventListenerKeyboard::create();
  keys->onKeyPressed = [set](Key k, cocos2d::Event*) { set(k, true); };
  keys->onKeyReleased = [set](Key k, cocos2d::Event*) { set(k, false); };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys,
                                                                      scene);
  display();
}
}  // namespace kitchen
