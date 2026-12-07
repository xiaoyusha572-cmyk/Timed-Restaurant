#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_INTERACTION_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_INTERACTION_H_

#include <array>
#include <cstddef>

#include "Map/KitchenMap.h"
#include "Player/DualInput.h"

namespace kitchen {
constexpr int kEmptyHand = 0;

struct StationRequest {
  Player player;
  int station_id;
  int held_item_id;
};

struct StationReply {
  bool accepted;
  int held_item_id;
};

enum class InteractionOutcome { kNoStation, kRejected, kAccepted };

// Applies synchronous station replies in input order on the game thread.
// The station handler owns the item and processing rules.
class PlayerHands {
 public:
  int HeldItem(Player player) const {
    return held_items_.at(static_cast<std::size_t>(player));
  }

  template <typename StationHandler>
  InteractionOutcome Interact(Player player, const KitchenMap& map, Cell cell,
                              Facing facing, StationHandler handle_station) {
    const int station_id = map.StationInFront(cell, facing);
    if (station_id == 0) return InteractionOutcome::kNoStation;

    auto& held_item = held_items_.at(static_cast<std::size_t>(player));
    const StationReply reply = handle_station({player, station_id, held_item});
    if (!reply.accepted) return InteractionOutcome::kRejected;
    held_item = reply.held_item_id;
    return InteractionOutcome::kAccepted;
  }

  void Reset() { held_items_.fill(kEmptyHand); }

 private:
  std::array<int, 2> held_items_{};
};
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_PLAYER_INTERACTION_H_
