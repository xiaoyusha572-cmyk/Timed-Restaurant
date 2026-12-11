#include "Player/InputProbe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <string>

#include "OrderFlow/kitchen_round.h"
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
      return "Served #" + std::to_string(result.orderId) + " +" +
             std::to_string(result.points);
    case DeliveryStatus::RoundInactive: return "Round stopped";
    case DeliveryStatus::Burned: return "Burned food";
    case DeliveryStatus::InvalidRecipe: return "Plate does not match a recipe";
    case DeliveryStatus::OrderExpired: return "Order expired";
    case DeliveryStatus::NoActiveOrder: return "No order for this dish";
    case DeliveryStatus::PlateUnavailable: return "Bring a plate to serve";
    case DeliveryStatus::None: return "";
  }
  return "";
}
}  // namespace

// Opt-in review overlay with a separate test kitchen.
void AttachInputProbe(cocos2d::Scene* scene, bool show_motion) {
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
      ? cocos2d::Label::createWithSystemFont("P1 / P2", "Arial", 13)
      : cocos2d::Label::createWithTTF("P1 / P2", "fonts/Marker Felt.ttf", 15);
  if (!label) {
    cocos2d::log("Input probe font unavailable");
    return;
  }
  if (show_motion) label->setAnchorPoint({0.5f, 1.0f});
  label->setPosition(240, show_motion ? 50 : 105);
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

    constexpr int kWidth = 12;
    constexpr int kHeight = 6;
    struct Placement {
      int id;
      Cell cell;
      const char* label;
    };
    constexpr Placement kPlacements[] = {
        {1, {3, 1}, "Meat"},
        {2, {10, 1}, "Tomato"},
        {3, {2, 4}, "Lettuce"},
        {kChopStation, {5, 4}, "Chop"},
        {kStoveStation, {8, 2}, "Stove"},
        {9, {8, 4}, "Plate"},
        {kServeStation, {10, 4}, "Serve"},
    };
    std::vector<int> tiles(kWidth * kHeight, 0);
    tiles[2 * kWidth + 5] = -1;
    for (const auto& placement : kPlacements) {
      tiles[placement.cell.y * kWidth + placement.cell.x] = placement.id;
    }
    auto& stations = probe->round.Stations();
    stations.AddStation(1, StationKind::Supply, Ingredient::Meat);
    stations.AddStation(2, StationKind::Supply, Ingredient::Tomato);
    stations.AddStation(3, StationKind::Supply, Ingredient::Lettuce);
    stations.AddStation(kChopStation, StationKind::CuttingBoard);
    stations.AddStation(kStoveStation, StationKind::Stove);
    stations.AddStation(9, StationKind::Plating);
    std::shared_ptr<KitchenMap> map = KitchenMap::Create(
        kWidth, kHeight, std::move(tiles), {{{3, 2}, {10, 2}}});
    if (!map) return;
    auto board = cocos2d::DrawNode::create();
    board->setPosition(0, 80);
    scene->addChild(board);
    for (int y = 0; y < map->Height(); ++y) {
      for (int x = 0; x < map->Width(); ++x) {
        if (map->Walkable({x, y})) continue;
        const auto color = map->StationAt({x, y})
                               ? cocos2d::Color4F::BLUE
                               : cocos2d::Color4F(0.5f, 0.5f, 0.5f, 1);
        board->drawSolidRect({static_cast<float>(x * kTileSize),
                              static_cast<float>(y * kTileSize)},
                             {static_cast<float>((x + 1) * kTileSize),
                              static_cast<float>((y + 1) * kTileSize)},
                             color);
      }
    }
    for (const auto& placement : kPlacements) {
      auto* caption =
          cocos2d::Label::createWithSystemFont(placement.label, "Arial", 10);
      if (!caption) continue;
      caption->setPosition((placement.cell.x + 0.5f) * kTileSize,
                           (placement.cell.y + 0.5f) * kTileSize);
      board->addChild(caption);
    }
    std::array<cocos2d::Label*, 2> markers{};
    for (unsigned i = 0; i < markers.size(); ++i) {
      auto marker = cocos2d::Label::createWithSystemFont(i == 0 ? "P1" : "P2",
                                                         "Arial", 24);
      if (!marker) return;
      // Fit the visible label inside the same square used by collision.
      const auto size = marker->getContentSize();
      const float extent = std::max(size.width, size.height);
      if (extent > 2 * kFootRadius) marker->setScale(2 * kFootRadius / extent);
      marker->setAnchorPoint({0.5f, 0.5f});
      marker->setTextColor(i == 0 ? cocos2d::Color4B::YELLOW
                                  : cocos2d::Color4B::GREEN);
      board->addChild(marker);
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

    const float top = cocos2d::Director::getInstance()->getVisibleSize().height;
    auto add_hud_label = [scene](float x, float y, float size) {
      auto* text = cocos2d::Label::createWithSystemFont(" ", "Arial", size);
      if (text) {
        text->setAnchorPoint({0, 1});
        text->setPosition(x, y);
        scene->addChild(text, 10);
      }
      return text;
    };
    auto* header = add_hud_label(12, top - 7, 21);
    auto* left_orders = add_hud_label(12, top - 36, 15);
    auto* right_orders = add_hud_label(246, top - 36, 15);
    auto* recipe_help = add_hud_label(12, 341, 12);
    auto* stove_status = add_hud_label(12, 71, 14);
    if (!header || !left_orders || !right_orders || !recipe_help || !stove_status) {
      return;
    }
    SetText(recipe_help,
            "Meat: heat   |   Tomato: chop then heat   |   Salad: chop both vegetables");
    refresh_round = [probe, header, left_orders, right_orders, stove_status]() {
      const auto hud = probe->round.GetHud();
      std::string heading = "Time " + SecondsText(hud.remainingSeconds) +
                            "   Score " + std::to_string(hud.score) + "/" +
                            std::to_string(hud.targetScore);
      if (hud.status == RoundStatus::Paused) heading += "   PAUSED";
      if (hud.status == RoundStatus::Finished) {
        heading += hud.targetReached ? "   TARGET REACHED" : "   ROUND OVER";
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
      SetText(left_orders, count == 0 ? "No active orders" : columns[0]);
      SetText(right_orders, columns[1]);

      StationSnapshot stove{};
      if (!probe->round.Stations().ReadStation(kStoveStation, stove)) return;
      switch (stove.processing) {
        case ProcessingStage::Heating:
          SetText(stove_status, "Stove: heating " +
              std::to_string(static_cast<int>(stove.progress * 100.0)) + "%");
          break;
        case ProcessingStage::Ready: SetText(stove_status, "Stove: ready"); break;
        case ProcessingStage::Burned: SetText(stove_status, "Stove: burned"); break;
        default: SetText(stove_status, "Stove: empty"); break;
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
        const char* feedback = "Station rejected request";
        switch (result.status) {
          case InteractionStatus::PlacedForChopping:
            feedback = "Ingredient placed: interact to chop";
            break;
          case InteractionStatus::Chopped:
            feedback = "Chopped: interact to pick up";
            break;
          case InteractionStatus::StartedHeating:
            feedback = "Heating: take after 3s, burns at 6s";
            break;
          case InteractionStatus::StillHeating:
            feedback = "Still heating";
            break;
          case InteractionStatus::StationEmpty:
            feedback = "Station empty";
            break;
          case InteractionStatus::StationOccupied:
            feedback = "Station occupied";
            break;
          case InteractionStatus::Discarded:
            feedback = "Burned food cleared";
            break;
          case InteractionStatus::Taken:
          case InteractionStatus::Supplied:
            feedback = "Picked up";
            break;
          case InteractionStatus::Plated:
            feedback = "Plated";
            break;
          case InteractionStatus::PlatePlaced:
            feedback = "Plate returned to station";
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
        probe->feedback[index] = "No station ahead";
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
  scene->addChild(label, 10);
  auto display = [probe, label, show_motion]() {
    std::string text;
    for (Player p : {Player::One, Player::Two}) {
      auto i = static_cast<unsigned>(p);
      auto d = probe->input.Movement(p);
      if (show_motion) {
        const int item = probe->hands.HeldItem(p);
        text += "P" + std::to_string(i + 1) + " hand: " +
                (item == kEmptyHand ? "empty" : std::to_string(item)) + "  " +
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
      label->setString(text + "  |  P1: WASD + E  |  P: Pause  R: Restart");
    } else {
      label->setString(text + " | Tab: switch | key " +
                       std::to_string(probe->last_key));
    }
  };
  auto set = [probe, display, interact, show_motion, refresh_round,
              restart_round](Key key, bool down) {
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
