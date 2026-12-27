#pragma once

#include <algorithm>
#include <array>
#include <vector>

namespace kitchen {
enum class Player { One, Two };
enum class Action { Left, Right, Up, Down, Interact };
struct Direction {
  int x, y;
};

// 按键状态按玩家和操作固定存储，交互请求按发生顺序追加。
class DualInput {
 public:
  void Set(Player player, Action action, bool down) {
    if (paused_) return;
    auto& held = keys_.at(static_cast<unsigned>(player))
                     .at(static_cast<unsigned>(action));
    // 交互键只在刚按下时生效，按住不放也只操作一次
    if (action == Action::Interact && down && !held)
      requests_.push_back(player);
    held = down;
  }
  // 同时按住相反方向时，两次移动互相抵消
  Direction Movement(Player player) const {
    const auto& keys = keys_.at(static_cast<unsigned>(player));
    const auto held = [&keys](Action action) {
      return keys.at(static_cast<unsigned>(action));
    };
    return {held(Action::Right) - held(Action::Left),
            held(Action::Up) - held(Action::Down)};
  }
  // 交换后内部队列为空，下一帧不会重复处理这批请求。
  std::vector<Player> TakeRequests() {
    std::vector<Player> result;
    result.swap(requests_);
    return result;
  }
  void ClearPlayer(Player player) {
    keys_.at(static_cast<unsigned>(player)) = {};
    requests_.erase(std::remove(requests_.begin(), requests_.end(), player),
                    requests_.end());
  }
  void Clear() {
    keys_ = {};
    requests_.clear();
  }
  bool paused() const { return paused_; }
  void SetPaused(bool paused) {
    // 只有暂停状态改变时才清空按键
    if (paused_ != paused) {
      Clear();
      paused_ = paused;
    }
  }

 private:
  std::array<std::array<bool, 5>, 2> keys_{};
  std::vector<Player> requests_;
  bool paused_ = false;
};
}
