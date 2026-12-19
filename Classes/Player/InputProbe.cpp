#include "Player/InputProbe.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

#include "FoodStation/station_feedback.h"
#include "Map/stove_route.h"
#include "OrderFlow/kitchen_round.h"
#include "OrderFlow/level_scenes.h"
#include "Player/DualInput.h"
#include "Player/chef_pose.h"
#include "Player/kitchen_view.h"
#include "Player/player_interaction.h"
#include "Player/player_motion.h"
#include "Player/station_actions.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
#include "Player/mac_game_keys.h"
#endif
#include "cocos2d.h"

namespace kitchen {
namespace {
using Key = cocos2d::EventKeyboard::KeyCode;
// One lifetime per scene. Rendering consumes positions, never owns them.
struct SessionState {
  std::array<PlayerPosition, 2> positions{};
  StoveCue cue;
  DualInput input;
  PlayerHands hands;
  std::array<WalkCycle, 2> cycles;
  std::array<Facing, 2> facing{{Facing::Right, Facing::Left}};
  std::array<std::string, 2> feedback;
  KitchenRound round;
  std::array<bool, 2> touching{};
  bool letters = false;
  int last_key = -1;
  std::array<std::string, 2> last{{"-", "-"}};
  std::array<unsigned, 2> presses{};

  bool ApplyKey(Key key, bool down) {
    last_key = static_cast<int>(key);
    if (key == Key::KEY_TAB && down) {
      letters = !letters;
      input.ClearPlayer(Player::Two);
      return false;
    }
    // Both P2 layouts use the same actions. P1 never changes bindings.
    struct Binding {
      Key standard;
      Key alternate;
      Player player;
      Action action;
    };
    static const Binding bindings[] = {
        {Key::KEY_A, Key::KEY_A, Player::One, Action::Left},
        {Key::KEY_D, Key::KEY_D, Player::One, Action::Right},
        {Key::KEY_W, Key::KEY_W, Player::One, Action::Up},
        {Key::KEY_S, Key::KEY_S, Player::One, Action::Down},
        {Key::KEY_E, Key::KEY_E, Player::One, Action::Interact},
        {Key::KEY_LEFT_ARROW, Key::KEY_J, Player::Two, Action::Left},
        {Key::KEY_RIGHT_ARROW, Key::KEY_L, Player::Two, Action::Right},
        {Key::KEY_UP_ARROW, Key::KEY_I, Player::Two, Action::Up},
        {Key::KEY_DOWN_ARROW, Key::KEY_K, Player::Two, Action::Down},
        {Key::KEY_RIGHT_SHIFT, Key::KEY_U, Player::Two, Action::Interact}};
    for (const auto& b : bindings) {
      if ((letters ? b.alternate : b.standard) != key) continue;
      static const char* names[] = {"Left", "Right", "Up", "Down", "Interact"};
      if (down)
        last[static_cast<unsigned>(b.player)] =
            names[static_cast<unsigned>(b.action)];
      input.Set(b.player, b.action, down);
      if (down && b.action != Action::Interact) {
        constexpr Facing kFacingByAction[] = {Facing::Left, Facing::Right,
                                              Facing::Up, Facing::Down};
        facing[static_cast<unsigned>(b.player)] =
            kFacingByAction[static_cast<unsigned>(b.action)];
      }
      return true;
    }
    return false;
  }
};

std::string SecondsText(double seconds) {
  return std::to_string(static_cast<int>(std::ceil(seconds))) + "s";
}

void SetText(cocos2d::Label* label, const std::string& text) {
  if (label->getString() != text) label->setString(text);
}

}  // namespace

void AttachInputProbe(cocos2d::Scene* scene, bool show_motion,
                      const ReviewLevel* level, bool trial) {
  auto session = std::make_shared<SessionState>();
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
  auto display = [session, label, show_motion]() {
    std::string text;
    for (Player p : {Player::One, Player::Two}) {
      auto i = static_cast<unsigned>(p);
      auto d = session->input.Movement(p);
      if (show_motion) {
        const int item = session->hands.HeldItem(p);
        text += "P" + std::to_string(i + 1) + " 手持 " +
                HeldName(session->round.Stations(), item) + "  " +
                session->feedback[i] + "\n";
        continue;
      }
      text += "P" + std::to_string(i + 1) + " (" + std::to_string(d.x) + "," +
              std::to_string(d.y) + ") actions " +
              std::to_string(session->presses[i]) + " last: " + session->last[i] +
              "\n";
    }
    text += session->letters ? "P2: I J K L + U" : "P2: Arrows + Right Shift";
    if (show_motion) {
      label->setString(text + "  |  P1: WASD + E  |  Tab 切换 P2 键位");
    } else {
      label->setString(text + " | Tab: switch | key " +
                       std::to_string(session->last_key));
    }
  };
  std::function<void(Player)> interact;
  std::function<void()> refresh_round;
  std::function<void()> restart_round;
  std::function<void(Key)> toggle_feedback;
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
    if (!session->round.Start(KitchenOrders(has_steamer), ScoringMode::Streak)) return;
    if (!RegisterKitchenStations(session->round.Stations(), selected.layout)) {
      label->setString("工位注册失败");
      return;
    }
    auto rows = std::make_shared<ReviewLayout>(selected.layout);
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
    const bool night = std::string(selected.id) == "corridors";
    screen::KitchenBackdrop(scene, night, false);
    auto* warning = cocos2d::DrawNode::create();
    board->addChild(warning, -1);
    const cocos2d::Color4F amber(1, 0.49f, 0.05f, 1);
    for (float edge : {-18.f, 18.f}) {
      for (float t = -18; t < 18; t += 9) {
        warning->drawSegment({edge, t}, {edge, t + 5}, 1, amber);
        warning->drawSegment({t, edge}, {t + 5, edge}, 1, amber);
      }
    }
    warning->drawSegment({-4, 13}, {0, 9}, 1.2f, amber);
    warning->drawSegment({4, 13}, {0, 9}, 1.2f, amber);
    auto* notice = screen::Text(scene, " ", 15, 480, 688, screen::kGold);
    auto* station_layer = cocos2d::Node::create();
    board->addChild(station_layer, -2);
    auto redraw = [station_layer, floor, edges, rows, map, board, night, warning, notice]() {
      warning->setVisible(false);
      notice->setVisible(false);
      floor->removeAllChildren();
      edges->removeAllChildren();
      auto layout = *rows;
      const Cell target = FindMarker(layout, 'T');
      if (target.x >= 0) layout[kReviewHeight - 1 - target.y][target.x] = '.';
      const float tile = kTileSize * board->getScale();
      screen::DrawLayout(floor, layout, tile, false, night, true);
      DrawKitchenEdges(edges, *map);
      SyncStationAnchors(station_layer, *map);
      if (target.x < 0) return;
      warning->setPosition((target.x + 0.5f) * kTileSize,
                           (target.y + 0.5f) * kTileSize);
      screen::Text(floor, "炉位", 16, (target.x + 0.5f) * tile,
                   (target.y + 0.5f) * tile, night ? screen::kPaper : screen::kInk);
    };
    redraw();
    const std::array<ChefView, 2> markers{{MakeChef(board, true),
                                          MakeChef(board, false)}};
    const auto station_view = std::make_shared<StationFeedbackView>(
        station_layer,
        std::array<cocos2d::Node*, 2>{{markers[0].carry, markers[1].carry}},
        std::array<cocos2d::Node*, 2>{{markers[0].body, markers[1].body}});
    station_layer->setOnExitCallback([station_view]() { station_view->Audio().StopAll(); });
    const auto refresh_stations = [session, station_view]() {
      station_view->Audio().SetRoundStatus(session->round.Status());
      station_view->Refresh(session->round.Stations(),
                            {{session->hands.HeldItem(Player::One),
                              session->hands.HeldItem(Player::Two)}});
    };
    auto place_players = [markers, map, session]() {
      session->cycles = {};
      session->touching = {};
      for (unsigned i = 0; i < markers.size(); ++i) {
        markers[i].impact->setVisible(false);
        markers[i].carry->setVisible(false);
        const auto spawn = map->Spawn(i);
        session->positions[i] = {(spawn.x + 0.5f) * kTileSize,
                                 (spawn.y + 0.5f) * kTileSize};
        UpdateChef(markers[i], *map, session->positions[i],
                   session->facing[i], 0);
      }
    };
    place_players();

    screen::Text(scene, screen::LevelTitle(selected), 23, 48, 684, screen::kGold, 0);
    auto* header = screen::Text(scene, " ", 21, 898, 684, screen::kPaper, 1);
    auto* left_orders = screen::Text(scene, " ", 17, 48, 659, screen::kPaper, 0);
    auto* right_orders = screen::Text(scene, " ", 17, 340, 659, screen::kPaper, 0);
    left_orders->setVisible(false);
    right_orders->setVisible(false);
    notice->setVisible(true);
    SetText(notice, "五料试做   ·   暂不结算");
    screen::Panel(scene, 355, 562, 250, 27, screen::kInk);
    auto* feedback_controls = screen::Text(
        scene, "M 音效：开   V 加工动画：开", 14, 480, 575, screen::kPaper);
    toggle_feedback = [station_view, feedback_controls, refresh_stations](Key key) {
      if (key == Key::KEY_M) {
        auto& audio = station_view->Audio();
        audio.SetMuted(!audio.IsMuted());
        if (!audio.IsMuted()) audio.PlaySoundCheck();
      } else {
        station_view->SetEffects(!station_view->HasEffects());
      }
      SetText(feedback_controls, std::string("M 音效：") +
          (station_view->Audio().IsMuted() ? "关" : "开") +
          "   V 加工动画：" + (station_view->HasEffects() ? "开" : "关"));
      refresh_stations();
    };
    auto* stove_status = screen::Text(scene, " ", 16, 48, 100, screen::kGold, 0);
    auto* steam_status = screen::Text(scene, " ", 16, 292, 100, screen::kGold, 0);
    screen::Text(scene, trial ? "P  暂停或继续     R  重新开始游戏     Esc  返回编辑"
                              : "P  暂停或继续     R  重新开始游戏     Esc  返回选关",
                 15, 912, 100, screen::kMint, 1);
    auto* streak = screen::Text(scene, " ", 17, 450, 684, screen::kGold);
    auto* served = screen::Text(scene, " ", 16, 900, 625, screen::kMint, 1);
    served->setVisible(false);
    streak->setVisible(false);
    left_orders->setAnchorPoint({0, 1});
    right_orders->setAnchorPoint({0, 1});
    auto* panel = cocos2d::LayerColor::create({9, 28, 27, 195});
    scene->addChild(panel, 30);
    screen::Panel(panel, 205, 210, 550, 300, screen::kPaper);
    auto* title = screen::Text(panel, " ", 34, 480, 449, screen::kInk);
    auto* points = screen::Text(panel, " ", 21, 480, 391, screen::kInk);
    auto* details = screen::Text(panel, " ", 17, 480, 345, screen::kInk);
    refresh_round = [session, header, left_orders, right_orders, stove_status, steam_status,
                     streak, served, panel, title, points, details, refresh_stations]() {
      refresh_stations();
      const auto hud = session->round.GetHud();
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
      if (session->round.Stations().ReadStation(kSteamerStation, steam)) {
        if (steam.processing == ProcessingStage::Steaming) {
          SetText(steam_status, "蒸制中 " +
              std::to_string(static_cast<int>(steam.progress * 100.0)) + "%");
        } else {
          SetText(steam_status, steam.processing == ProcessingStage::Ready
              ? "已蒸好，可以取出" : "蒸锅空闲");
        }
      }
      StationSnapshot stove{};
      if (!session->round.Stations().ReadStation(kStoveStation, stove)) return;
      switch (stove.processing) {
        case ProcessingStage::Heating:
          SetText(stove_status, "炉子加热中 " +
              std::to_string(static_cast<int>(stove.progress * 100.0)) + "%");
          break;
        case ProcessingStage::Ready:
          SetText(stove_status, stove.burnWarning ? "即将烧焦，请取出"
                                                 : "炉子已熟，可以取出");
          break;
        case ProcessingStage::Burned: SetText(stove_status, "已烧焦，空手交互清理"); break;
        default: SetText(stove_status, "炉子空闲"); break;
      }
    };
    restart_round = [session, place_players, rows, map, selected, redraw, station_view]() {
      if (!session->round.Restart()) return;
      station_view->Reset();
      session->cue = StoveCue{};
      *rows = selected.layout;
      *map = *LoadReviewLayout(*rows);
      redraw();
      session->hands.Reset();
      session->input.Clear();
      session->input.SetPaused(false);
      session->facing = {{Facing::Right, Facing::Left}};
      session->feedback = {};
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

    interact = [session, map, markers, station_view](Player player) {
      const auto index = static_cast<unsigned>(player);
      const auto facing = session->facing[index];
      const Cell cell = InteractionCell(*map, session->positions[index], facing);
      StationActionFeedback event;
      session->feedback[index] = InteractAt(
          session->round, session->hands, player, *map, cell, facing, &event);
      station_view->Interact(index, event);
      markers[index].carry->setVisible(session->hands.HeldItem(player) != kEmptyHand);
    };
    const std::array<cocos2d::Label*, 2> hints{{
        screen::Text(scene, "", 16, 115, 50, screen::kGold),
        screen::Text(scene, "", 16, 845, 50, screen::kMint)}};
    auto* trace = std::getenv("KITCHEN_TRACE_LEFT")
                      ? screen::Text(scene, " ", 15, 470, 100, screen::kGold)
                      : nullptr;
    scene->schedule(
        [session, markers, map, hints, refresh_round, trace, rows, redraw, warning,
         notice, station_view](float seconds) {
          const double effective_seconds = session->round.Advance(seconds);
          if (effective_seconds > 0) {
            const auto& players = session->positions;
            auto& food = session->round.Stations();
            const bool moved = UpdateStove(food, *map, *rows, players);
            bool move_warning = false;
            if (moved) redraw();
            StationSnapshot stove{};
            if (food.ReadStation(kStoveStation, stove)) {
              const auto state = session->cue.Advance(
                  effective_seconds, moved, stove.relocation);
              const bool visible = state != StoveCue::State::Hidden;
              move_warning = state == StoveCue::State::Soon;
              warning->setVisible(visible);
              notice->setVisible(true);
              if (!visible) SetText(notice, "五料试做   ·   暂不结算");
              if (visible)
                SetText(notice, state == StoveCue::State::Blocked
                                    ? "! 炉位受阻，等待让开" : "! 烤炉即将移位");
            }
            station_view->Audio().SetRoundStatus(session->round.Status());
            station_view->Advance(effective_seconds, moved, move_warning);
            const auto next = MovePair(
                *map, players,
                {{session->input.Movement(Player::One),
                  session->input.Movement(Player::Two)}},
                static_cast<float>(effective_seconds));
            for (unsigned i = 0; i < markers.size(); ++i) {
              const auto before = players[i];
              const auto position = next[i];
              if (trace && i == 0) {
                const auto move = session->input.Movement(Player::One);
                const char* state = move.x >= 0 ? "无左移输入"
                                    : position.x < before.x ? "向左移动"
                                                           : "左侧受阻";
                SetText(trace, std::string(state) + "  x=" +
                                   std::to_string(std::lround(position.x)) +
                                   " y=" + std::to_string(std::lround(position.y)));
              }
              const auto dir = session->input.Movement(static_cast<Player>(i));
              const bool contact = (dir.x && position.x == before.x) ||
                                   (dir.y && position.y == before.y);
              if (contact && !session->touching[i]) {
                auto* hit = markers[i].impact;
                hit->stopAllActions();
                hit->setVisible(true);
                hit->runAction(cocos2d::Sequence::create(
                    cocos2d::DelayTime::create(0.12f), cocos2d::Hide::create(), nullptr));
                auto* body = markers[i].body;
                body->stopAllActions();
                body->runAction(cocos2d::Sequence::create(
                    cocos2d::ScaleTo::create(0.04f, 1.06f, 0.91f),
                    cocos2d::ScaleTo::create(0.06f, 1.f), nullptr));
              }
              session->touching[i] = contact;
              const auto target = HighlightCell(*map, position, session->facing[i]);
              const int id = map->StationAt(target);
              const int hand = session->hands.HeldItem(static_cast<Player>(i));
              const auto hint = ActionHint(food, id, hand);
              SetText(hints[i], hint.empty() ? "" :
                      (i == 0 ? "P1  " : "P2  ") + hint);
              UpdateChef(markers[i], *map, position, session->facing[i],
                         session->cycles[i].Step(before, position));
            }
            session->positions = next;
          }
          session->input.SetPaused(session->round.Status() != RoundStatus::Running);
          refresh_round();
        },
        "kitchen_round");
    refresh_round();
  }
  auto set = [session, display, interact, show_motion, refresh_round,
              restart_round, leave_round, toggle_feedback](Key key, bool down) {
    if (show_motion && !down && key == Key::KEY_ESCAPE) {
      leave_round();
      return;
    }
    if (show_motion && !down && (key == Key::KEY_M || key == Key::KEY_V)) {
      if (toggle_feedback) toggle_feedback(key);
      return;
    }
    if (show_motion && !down && (key == Key::KEY_P || key == Key::KEY_R)) {
      if (key == Key::KEY_P) {
        session->round.TogglePause();
        session->input.SetPaused(session->round.Status() != RoundStatus::Running);
      } else {
        restart_round();
      }
      refresh_round();
      display();
      return;
    }
    if (show_motion && session->round.Status() != RoundStatus::Running) return;
    if (session->ApplyKey(key, down)) {
      for (auto p : session->input.TakeRequests()) {
        ++session->presses[static_cast<unsigned>(p)];
        if (interact) interact(p);
      }
      if (refresh_round) refresh_round();
    }
    display();
  };
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
  if (show_motion) {
    InstallGameKeys(scene, set, [session]() { session->input.Clear(); });
  }
#endif
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_MAC
  auto* lost = cocos2d::EventListenerCustom::create(
      cocos2d::GLViewImpl::EVENT_WINDOW_UNFOCUSED,
      [session](cocos2d::EventCustom*) { session->input.Clear(); });
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(lost, scene);
#endif
  auto keys = cocos2d::EventListenerKeyboard::create();
  keys->onKeyPressed = [set](Key k, cocos2d::Event*) { set(k, true); };
  keys->onKeyReleased = [set](Key k, cocos2d::Event*) { set(k, false); };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys,
                                                                      scene);
  display();
}
}  // namespace kitchen
