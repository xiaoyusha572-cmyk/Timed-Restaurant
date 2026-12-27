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

// 每位玩家只保存一个持物编号，零表示空手。食材状态和餐盘内容由工位系统维护。
class PlayerHands {
 public:
  int HeldItem(Player player) const {
    return held_items_.at(static_cast<std::size_t>(player));
  }

  // 由调用方提供工位处理逻辑，持物模块只根据回复更新物品编号。
  template <typename StationHandler>
  InteractionOutcome Interact(Player player, const KitchenMap& map, Cell cell,
                              Facing facing, StationHandler handle_station) {
    const int station_id = map.StationInFront(cell, facing);
    if (station_id == 0) return InteractionOutcome::kNoStation;

    auto& held_item = held_items_.at(static_cast<std::size_t>(player));
    const StationReply reply = handle_station({player, station_id, held_item});
    // 只有操作成功才能覆盖持物编号，避免被拒绝时误清空手中的物品。
    if (!reply.accepted) return InteractionOutcome::kRejected;
    held_item = reply.held_item_id;
    return InteractionOutcome::kAccepted;
  }

  void Reset() { held_items_.fill(kEmptyHand); }

 private:
  std::array<int, 2> held_items_{};
};
}
