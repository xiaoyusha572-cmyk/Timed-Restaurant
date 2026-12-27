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
#include "OrderFlow/round_hud.h"
#include "Player/movement_cues.h"
#include "Player/player_controls.h"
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
// 同一场景的键盘事件和逐帧更新共享这份对局状态。
struct SessionState {
  PlayerControls controls;
  MovementCues movement_cues;
  unsigned next_step = 0;
  StoveCue cue;
  float light_time = 0;
  PlayerHands hands;
  std::array<std::unique_ptr<ChefView>, 2> chefs;
  KitchenRound round;
  int last_key = -1;
  std::array<std::string, 2> last{{"-", "-"}};
  std::array<unsigned, 2> presses{};

  // 按玩家和按键更新操作状态
  bool ApplyKey(Key key, bool down) {
    last_key = static_cast<int>(key);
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
        {Key::KEY_SLASH, Player::Two, Action::Interact}};
    for (const auto& b : bindings) {
      if (b.key != key) continue;
      static const char* names[] = {"Left", "Right", "Up", "Down", "Interact"};
      if (down)
        last[static_cast<unsigned>(b.player)] =
            names[static_cast<unsigned>(b.action)];
      controls.Set(b.player, b.action, down);
      return true;
    }
    return false;
  }
};

void SetText(cocos2d::Label* label, const std::string& text) {
  if (label->getString() != text) label->setString(text);
}

// 根据烤炉的移动时间和目标位置更新提示
void UpdateStoveHint(SessionState& session, StationView& view,
                     double effective_seconds, bool moved,
                     cocos2d::Node* warning, cocos2d::Node* blocked,
                     cocos2d::Label* notice) {
  auto& food = session.round.Stations();
  bool move_warning = false;
  bool stove_blocked = false;
  StationSnapshot stove{};
  if (food.ReadStation(kStoveStation, stove)) {
    const auto state = session.cue.Advance(
        effective_seconds, moved, stove.relocation);
    const bool visible = state != StoveCue::State::Hidden;
    move_warning = state == StoveCue::State::Soon;
    warning->setVisible(move_warning);
    stove_blocked = state == StoveCue::State::Blocked;
    blocked->setVisible(stove_blocked);
    if (move_warning) {
      const float wave = std::sin(session.light_time * 6.f);
      warning->setScale(0.97f + 0.03f * wave);
    }
    notice->setVisible(visible);
    if (visible)
      SetText(notice, state == StoveCue::State::Blocked
                          ? "! 炉位受阻，等待让开" : "! 烤炉即将移位");
  }
  view.Audio().SetRoundStatus(session.round.Status());
  view.Advance(effective_seconds, moved, move_warning);
  if (session.movement_cues.EnteredBlockedStove(stove_blocked)) {
    view.Audio().PlayOneShot("player/blocked.wav", 0.67f);
  }
}

// 播放脚步声或碰撞声
void PlayMoveSound(SessionState& session, KitchenAudio& audio, MovementCues::Sound sound) {
  using Sound = MovementCues::Sound;
  switch (sound) {
    case Sound::Step: {
      static const char* steps[] = {"player/step.wav", "player/step2.wav",
                                    "player/step3.wav", "player/step4.wav"};
      audio.PlayOneShot(steps[session.next_step++ % 4], 0.80f);
      break;
    }
    case Sound::Bump:
      audio.PlayOneShot("player/bump.wav", 0.88f);
      break;
    case Sound::Wall:
      audio.PlayOneShot("player/wall.wav", 0.81f);
      break;
    case Sound::None:
      break;
  }
}

void MovePlayers(SessionState& session, const KitchenMap& map, float dt,
                 KitchenAudio& audio, cocos2d::Label* trace,
                 const std::array<cocos2d::Label*, 2>& hints, cocos2d::Label* shortcuts) {
  // Advance 会原地更新位置，先复制旧值，才能用实际位移计算步幅和脚步声。
  const auto players = session.controls.positions();
  const auto directions = session.controls.Advance(map, dt);
  const auto& next = session.controls.positions();
  PlayMoveSound(session, audio, session.movement_cues.Advance(
                               players, next, directions, dt));
  for (unsigned i = 0; i < session.controls.Count(); ++i) {
    const auto before = players[i];
    const auto position = next[i];
    if (trace && i == 0) {
      const auto move = directions[0];
      const char* state = move.x >= 0 ? "无左移输入"
                          : position.x < before.x ? "向左移动"
                                                 : "左侧受阻";
      SetText(trace, std::string(state) + "  x=" +
                         std::to_string(std::lround(position.x)) +
                         " y=" + std::to_string(std::lround(position.y)));
    }
    const auto facing = session.controls.facing(i);
    const auto target = HighlightCell(map, position, facing);
    const int id = map.StationAt(target);
    const int hand = session.hands.HeldItem(static_cast<Player>(i));
    const auto hint = ActionHint(session.round.Stations(), id, hand);
    if (i == 1) shortcuts->setVisible(hint.empty());
    SetText(hints[i], hint.empty() ? "" :
            (i == 0 ? "P1  " : "P2  ") + hint);
    session.chefs[i]->Advance(before, position, directions[i],
                                facing, target, dt);
  }
}

// 把按键事件交给当前场景
void BindKeys(cocos2d::Scene* scene, bool show_motion,
              const std::shared_ptr<SessionState>& session,
              const std::function<void(Key, bool)>& set) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
  if (show_motion) {
    InstallGameKeys(scene, set, [session]() { session->controls.Clear(); });
  }
#endif
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_MAC
  // 切到别的窗口时清空按键，避免松手后还在走
  auto* lost = cocos2d::EventListenerCustom::create(
      cocos2d::GLViewImpl::EVENT_WINDOW_UNFOCUSED,
      [session](cocos2d::EventCustom*) { session->controls.Clear(); });
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(lost, scene);
#endif
  auto keys = cocos2d::EventListenerKeyboard::create();
  keys->onKeyPressed = [set](Key k, cocos2d::Event*) { set(k, true); };
  keys->onKeyReleased = [set](Key k, cocos2d::Event*) { set(k, false); };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys,
                                                                      scene);
}

}

// 正式对局和键盘测试共用这个入口
void InitSession(cocos2d::Scene* scene, bool show_motion,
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
  std::shared_ptr<screen::RoundHud> hud;
  auto display = [session, label, show_motion]() {
    if (show_motion) return;
    std::string text;
    for (Player p : {Player::One, Player::Two}) {
      auto i = static_cast<unsigned>(p);
      auto d = session->controls.Movement(p);
      text += "P" + std::to_string(i + 1) + " (" + std::to_string(d.x) + "," +
              std::to_string(d.y) + ") actions " +
              std::to_string(session->presses[i]) + " last: " + session->last[i] +
              "\n";
    }
    text += "P2: 方向键 + /";
    label->setString(text + " | key " + std::to_string(session->last_key));
  };
  std::function<void(Player)> interact;
  std::function<void()> refresh_round;
  std::function<void()> restart_round;
  const bool solo = level && level->solo;
  // 试玩结束回编辑器，正常对局结束回选关
  const auto leave_round = [trial, solo]() {
    auto* director = cocos2d::Director::getInstance();
    if (trial) director->popScene();
    else director->replaceScene(CreateLevelMenu(solo));
  };
  if (show_motion) {
    const ReviewLevel& selected = level ? *level : Levels().front();
    std::shared_ptr<KitchenMap> map = LoadLayout(selected.layout);
    if (!map) {
      label->setString("关卡加载失败");
      return;
    }
    if (!session->round.StartLevel(selected)) {
      label->setString("没有可做的菜，请补齐供料点和工位");
      screen::Button(scene, trial ? "返回编辑" : "返回选关", 480, 360, 180,
                     screen::kGold, leave_round);
      return;
    }
    if (!RegisterKitchenStations(session->round.Stations(), selected.layout)) {
      label->setString("工位注册失败");
      return;
    }
    auto rows = std::make_shared<ReviewLayout>(selected.layout);
    auto* board = cocos2d::Node::create();
    board->setPosition(screen::kPlayLeft, screen::kPlayBottom);
    board->setScale(screen::kPlayTile / kTileSize);
    scene->addChild(board);
    // 画地图和判断碰撞都按每格 40 个单位计算
    auto* floor = cocos2d::Node::create();
    floor->setPosition(board->getPosition());
    scene->addChild(floor, -1);
    auto* light = cocos2d::DrawNode::create();
    scene->addChild(light, -1);
    light->setPosition(board->getPosition());
    light->setScale(screen::kPlayTile / 72.f);
    auto* edges = cocos2d::Node::create();
    board->addChild(edges, -2);
    const bool night = std::string(selected.id) == "corridors";
    screen::DrawKitchenBg(scene, night, false);
    auto* warning = screen::MakeStoveHint(board, false);
    auto* blocked = screen::MakeStoveHint(board, true);
    auto* notice = screen::Text(scene, " ", 15, 480, 100, screen::kGold);
    auto* station_layer = cocos2d::Node::create();
    board->addChild(station_layer, -2);
    // 取放物品和重开时才需要更新工位的空闲标记
    auto sync_sign = [session, station_layer](int id) {
      auto* anchor = StationAnchor(station_layer, id);
      if (!anchor || !anchor->isVisible()) return;
      auto* sign = anchor->getChildByName("idle-sign");
      if (!sign) return;
      StationSnapshot state{};
      sign->setVisible(session->round.Stations().ReadStation(id, state)
                       && state.item == kNoFoodItem);
    };
    // 移炉后按新布局重画工位
    auto redraw = [sync_sign, station_layer, floor, edges, rows, map, board, night, warning, blocked, notice]() {
      warning->setVisible(false);
      blocked->setVisible(false);
      notice->setVisible(false);
      floor->removeAllChildren();
      edges->removeAllChildren();
      const Cell target = FindMarker(*rows, 'T');
      const float tile = kTileSize * board->getScale();
      screen::DrawLayout(floor, *rows, tile, false, night, true);
      if (night) DrawKitchenEdges(edges, *map);
      SyncStationAnchors(station_layer, *map, night);
      for (auto* anchor : station_layer->getChildren()) sync_sign(anchor->getTag());
      if (target.x < 0) return;
      warning->setPosition((target.x + 0.5f) * kTileSize,
                           (target.y + 0.5f) * kTileSize);
      blocked->setPosition(warning->getPosition());
    };
    redraw();
    auto& chefs = session->chefs;
    for (unsigned i = 0; i < (solo ? 1u : 2u); ++i)
      chefs[i].reset(new ChefView(board, i == 0));
    // 单人局只画一名厨师，第二个位置留给工位接口
    auto* unused = cocos2d::Node::create();
    unused->setVisible(false);
    board->addChild(unused);
    const auto station_view = std::make_shared<StationView>(
        station_layer,
        std::array<cocos2d::Node*, 2>{{chefs[0]->carry(), solo ? unused : chefs[1]->carry()}},
        std::array<cocos2d::Node*, 2>{{chefs[0]->body(), solo ? unused : chefs[1]->body()}});
    station_layer->setOnExitCallback([station_view]() { station_view->Audio().StopAll(); });
    const auto refresh_stations = [session, station_view]() {
      station_view->Audio().SetRoundStatus(session->round.Status());
      station_view->Refresh(session->round.Stations(),
                            {{session->hands.HeldItem(Player::One),
                              session->hands.HeldItem(Player::Two)}});
    };
    // 每次开局都从地图标好的出生点出发
    auto place_players = [map, session, light, night, solo]() {
      session->light_time = 0;
      DrawWindowLight(light, night, 0);
      session->controls.Reset(*map, solo);
      session->movement_cues = MovementCues{};
      session->next_step = 0;
      for (unsigned i = 0; i < session->controls.Count(); ++i) {
        const auto position = session->controls.positions()[i];
        const auto facing = session->controls.facing(i);
        session->chefs[i]->Reset(position, facing,
                                 HighlightCell(*map, position, facing));
      }
    };
    place_players();

    label->setVisible(false);
    hud = std::make_shared<screen::RoundHud>(scene, selected, trial);
    auto* shortcuts = screen::Text(scene, trial ? "R  重新开始游戏    Esc  返回编辑"
                              : "R  重新开始游戏    Esc  返回选关",
                 15, 912, 100, screen::kMint, 1);
    hud->BindVolume([station_view](int value) {
      station_view->Audio().SetVolume(value / 100.f);
      station_view->Audio().SetMuted(value == 0);
    });
    auto* view = hud.get();
    refresh_round = [session, refresh_stations, view]() {
      refresh_stations();
      StationSnapshot stove{};
      view->StoveBurned(session->round.Stations().ReadStation(kStoveStation, stove) &&
                        stove.processing == ProcessingStage::Burned);
      view->Refresh(session->round.GetHud());
      for (Player p : {Player::One, Player::Two}) {
        if (static_cast<unsigned>(p) >= session->controls.Count()) continue;
        view->Hand(static_cast<unsigned>(p), HeldName(session->round.Stations(), session->hands.HeldItem(p)));
      }
    };
    // 重开时把烤炉放回原位，清空厨师手里的物品
    restart_round = [session, place_players, rows, map, selected, redraw, station_view]() {
      auto initial_map = LoadLayout(selected.layout);
      if (!initial_map || !session->round.Restart()) return;
      station_view->Reset();
      session->cue = StoveCue{};
      *rows = selected.layout;
      // 多个回调共享同一张地图。重开时恢复对象内容，让所有回调都读到初始炉位。
      *map = *initial_map;
      redraw();
      session->hands.Reset();
      place_players();
    };

    hud->Bind([session, refresh_round]() {
      session->round.TogglePause();
      session->controls.SetPaused(session->round.Status() != RoundStatus::Running);
      refresh_round();
    }, [restart_round, refresh_round]() {
      restart_round();
      refresh_round();
    }, leave_round);

    // 把出餐口的格子坐标换成屏幕上的位置
    const auto exit = FindMarker(selected.layout, 'S');
    const auto exitPoint = board->convertToWorldSpace(
        {(exit.x + .5f) * kTileSize, (exit.y + .5f) * kTileSize});
    // 按厨师面前的工位处理这次操作
    interact = [session, map, hud, exitPoint, station_view, sync_sign](Player player) {
      const auto index = static_cast<unsigned>(player);
      const auto aim = session->controls.Aim(*map, player);
      StationActionFeedback event;
      DeliveryResult delivery{};
      const auto message = InteractAt(
          session->round, session->hands, player, *map, aim.approach,
          aim.facing, &event, &delivery);
      hud->Interaction(index, message, delivery, exitPoint);
      station_view->Interact(index, event);
      // 其他取放声已经在工位里播放过了
      if (event.accepted && event.status == InteractionStatus::StartedHeating) {
        station_view->Audio().PlayOneShot("player/oven_slide.wav", 0.68f);
      } else if (event.accepted &&
                 event.status == InteractionStatus::StartedSteaming) {
        station_view->Audio().PlayOneShot("player/steamer_drop.wav", 0.78f);
      }
      sync_sign(event.station);
      session->chefs[index]->Interact(
          event.accepted, session->hands.HeldItem(player) != kEmptyHand);
    };
    const std::array<cocos2d::Label*, 2> hints{{
        screen::Text(scene, "", 16, 174, 100, screen::kGold),
        screen::Text(scene, "", 16, 790, 100, screen::kMint)}};
    auto* trace = std::getenv("KITCHEN_TRACE_LEFT")
                      ? screen::Text(scene, " ", 15, 470, 100, screen::kGold)
                      : nullptr;
    scene->schedule(
        [session, map, hints, refresh_round, trace, rows, redraw, warning, blocked,
         notice, station_view, light, night, hud, shortcuts](float seconds) {
          // 用本帧实际经过的营业时间更新场景
          const double effective_seconds = session->round.Advance(seconds);
          if (effective_seconds > 0) {
            session->light_time += static_cast<float>(effective_seconds);
            DrawWindowLight(light, night, session->light_time);
            // 先用当前站位检查能否移炉，再让玩家按更新后的地图移动。
            const bool moved = UpdateStove(session->round.Stations(), *map, *rows,
                                           session->controls.positions());
            if (moved) redraw();
            UpdateStoveHint(*session, *station_view, effective_seconds,
                            moved, warning, blocked, notice);
            MovePlayers(*session, *map, static_cast<float>(effective_seconds),
                        station_view->Audio(), trace, hints, shortcuts);
          }
          session->controls.SetPaused(session->round.Status() != RoundStatus::Running);
          refresh_round();
          // 打烊后计时停止，结算页的星星还要依次亮起
          hud->TickFeedback(seconds);
        },
        "kitchen_round");
    refresh_round();
  }
  // 先处理界面按键，暂停时不再移动厨师
  auto set = [session, display, interact, show_motion, refresh_round, hud](Key key, bool down) {
    if (hud && !down && hud->HandleKey(key)) return;
    if (show_motion && session->round.Status() != RoundStatus::Running) return;
    if (session->ApplyKey(key, down)) {
      for (auto p : session->controls.TakeRequests()) {
        ++session->presses[static_cast<unsigned>(p)];
        if (interact) interact(p);
      }
      if (refresh_round) refresh_round();
    }
    display();
  };
  BindKeys(scene, show_motion, session, set);
  display();
}
}
