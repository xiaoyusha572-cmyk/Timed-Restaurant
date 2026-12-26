#pragma once

#include <array>
#include <cstddef>

#include "Map/KitchenMap.h"
#include "Player/DualInput.h"

namespace kitchen {
constexpr int kEmptyHand = 0;

// 发给工位的操作请求
struct StationRequest {
  Player player;
  int station_id;
  int held_item_id;
};

// 工位处理后的持物结果
struct StationReply {
  bool accepted;
  int held_item_id;
};

enum class InteractionOutcome { kNoStation, kRejected, kAccepted };

// 按玩家操作的先后顺序更新手上的物品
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
    // 工位拒绝操作时保留原来的物品
    if (!reply.accepted) return InteractionOutcome::kRejected;
    held_item = reply.held_item_id;
    return InteractionOutcome::kAccepted;
  }

  void Reset() { held_items_.fill(kEmptyHand); }

 private:
  std::array<int, 2> held_items_{};
};
}
