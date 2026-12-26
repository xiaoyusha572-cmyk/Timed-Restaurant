#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_CONTROLS_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_CONTROLS_H_

#include <array>
#include <vector>

#include "Player/player_motion.h"

namespace kitchen {

// Snapshot the approach cell and facing together before dispatching an action.
struct PlayerAim {
  Cell approach;
  Facing facing;
};

// Both players move from the same frame so neither gets update-order priority.
class PlayerControls {
 public:
  void Reset(const KitchenMap& map, bool solo = false) {
    solo_ = solo;
    input_ = DualInput{};
    facing_ = {{Facing::Right, Facing::Left}};
    for (unsigned i = 0; i < positions_.size(); ++i) {
      positions_[i] = StationCenter(map.Spawn(i));
    }
    // 不让第二个出生点挡路或占住要移过去的炉位。
    if (solo_) positions_[1] = {-80.f, -80.f};
  }

  unsigned Count() const { return solo_ ? 1u : 2u; }

  void Set(Player player, Action action, bool down) {
    if (input_.paused() || (solo_ && player == Player::Two)) return;
    input_.Set(player, action, down);
    if (!down) return;
    auto& facing = facing_.at(static_cast<unsigned>(player));
    switch (action) {
      case Action::Left: facing = Facing::Left; break;
      case Action::Right: facing = Facing::Right; break;
      case Action::Up: facing = Facing::Up; break;
      case Action::Down: facing = Facing::Down; break;
      case Action::Interact: break;
    }
  }

  void SetPaused(bool paused) { input_.SetPaused(paused); }
  void Clear() { input_.Clear(); }
  std::vector<Player> TakeRequests() { return input_.TakeRequests(); }
  Direction Movement(Player player) const { return input_.Movement(player); }
  Facing facing(unsigned i) const { return facing_.at(i); }
  const std::array<PlayerPosition, 2>& positions() const { return positions_; }

  std::array<Direction, 2> Advance(const KitchenMap& map, float seconds) {
    const std::array<Direction, 2> moves{{Movement(Player::One),
                                          Movement(Player::Two)}};
    if (!input_.paused()) {
      if (solo_) positions_[0] = MoveOnMap(map, positions_[0], moves[0], seconds);
      else positions_ = MovePair(map, positions_, moves, seconds);
    }
    return moves;
  }

  PlayerAim Aim(const KitchenMap& map, Player player) const {
    const unsigned i = static_cast<unsigned>(player);
    return {InteractionCell(map, positions_.at(i), facing(i)), facing(i)};
  }

 private:
  bool solo_ = false;
  DualInput input_;
  std::array<PlayerPosition, 2> positions_{};
  std::array<Facing, 2> facing_{{Facing::Right, Facing::Left}};
};

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_CONTROLS_H_
