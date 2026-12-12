#include "Player/InputProbe.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

#include "FoodStation/food_station.h"
#include "Map/review_levels.h"
#include "Player/DualInput.h"
#include "Player/player_interaction.h"
#include "Player/player_motion.h"
#include "cocos2d.h"

namespace kitchen {
namespace {
constexpr int kChopStation = 6;
constexpr int kServeStation = 10;
}  // namespace

// Opt-in review overlay with a separate test kitchen.
void AttachInputProbe(cocos2d::Scene* scene, bool show_motion) {
  using Key = cocos2d::EventKeyboard::KeyCode;
  struct Probe {
    DualInput input;
    PlayerHands hands;
    std::array<Facing, 2> facing{{Facing::Right, Facing::Left}};
    std::array<std::string, 2> feedback;
    FoodStations stations;
    bool letters = false;
    int last_key = -1;
    std::array<std::string, 2> last{{"-", "-"}};
    std::array<unsigned, 2> presses{};
  };
  auto probe = std::make_shared<Probe>();
  auto label =
      cocos2d::Label::createWithTTF("P1 / P2", "fonts/Marker Felt.ttf", 15);
  if (!label) {
    cocos2d::log("Input probe font unavailable");
    return;
  }
  label->setPosition(240, show_motion ? 42 : 105);
  std::function<void(Player)> interact;
  if (show_motion) {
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
        {7, {8, 2}, "Stove"},
        {9, {8, 4}, "Plate"},
        {kServeStation, {10, 4}, "Serve*"},
    };
    std::vector<int> tiles(kWidth * kHeight, 0);
    tiles[2 * kWidth + 5] = -1;
    for (const auto& placement : kPlacements) {
      tiles[placement.cell.y * kWidth + placement.cell.x] = placement.id;
    }
    probe->stations.AddStation(1, StationKind::Supply, Ingredient::Meat);
    probe->stations.AddStation(2, StationKind::Supply, Ingredient::Tomato);
    probe->stations.AddStation(3, StationKind::Supply, Ingredient::Lettuce);
    probe->stations.AddStation(kChopStation, StationKind::CuttingBoard);
    probe->stations.AddStation(7, StationKind::Stove);
    probe->stations.AddStation(9, StationKind::Plating);
    std::shared_ptr<KitchenMap> map = KitchenMap::Create(
        kWidth, kHeight, std::move(tiles), {{{3, 2}, {10, 2}}});
    if (const char* level = std::getenv("KITCHEN_REVIEW_LEVEL")) {
      map = LoadReviewLevel(level);
    }
    if (!map) {
      label->setString("Unknown or invalid review level");
      scene->addChild(label, 10);
      return;
    }
    auto board = cocos2d::DrawNode::create();
    board->setPosition(0, 80);
    scene->addChild(board);
    for (int y = 0; y < map->Height(); ++y) {
      for (int x = 0; x < map->Width(); ++x) {
        if (map->Walkable({x, y})) continue;
        for (const auto& placement : kPlacements) {
          if (placement.id != map->StationAt({x, y})) continue;
          auto* caption = cocos2d::Label::createWithSystemFont(placement.label,
                                                               "Arial", 10);
          if (caption) {
            caption->setPosition((x + 0.5f) * kTileSize,
                                 (y + 0.5f) * kTileSize);
            board->addChild(caption);
          }
          break;
        }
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
      auto spawn = map->Spawn(i);
      marker->setPosition((spawn.x + 0.5f) * kTileSize,
                          (spawn.y + 0.5f) * kTileSize);
      board->addChild(marker);
      markers[i] = marker;
    }
    interact = [probe, markers, map](Player player) {
      const auto index = static_cast<unsigned>(player);
      const auto position = markers[index]->getPosition();
      const Cell cell =
          InteractionCell(*map, {position.x, position.y}, probe->facing[index]);
      auto handler = [probe,
                      index](const StationRequest& request) -> StationReply {
        if (request.station_id == kServeStation) {
          probe->feedback[index] = "Station connection pending";
          return {false, request.held_item_id};
        }
        const auto result = probe->stations.TryInteract(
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
        [probe, markers, map](float seconds) {
          probe->stations.Advance(seconds);
          for (unsigned i = 0; i < markers.size(); ++i) {
            auto marker = markers[i];
            auto position = MoveOnMap(
                *map, {marker->getPositionX(), marker->getPositionY()},
                probe->input.Movement(static_cast<Player>(i)), seconds);
            marker->setPosition(position.x, position.y);
          }
        },
        "stage_two_motion");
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
    label->setString(text + " | Tab: switch | key " +
                     std::to_string(probe->last_key));
  };
  auto set = [probe, display, interact](Key key, bool down) {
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
