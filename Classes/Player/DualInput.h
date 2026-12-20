#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_DUALINPUT_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_DUALINPUT_H_
#include <algorithm>
#include <array>
#include <vector>

namespace kitchen {
enum class Player { One, Two };
enum class Action { Left, Right, Up, Down, Interact };
struct Direction {
  int x, y;
};

// The keyboard adapter translates physical keys before calling Set.
class DualInput {
 public:
  void Set(Player player, Action action, bool down) {
    if (paused_) return;
    auto& held = keys_.at(static_cast<unsigned>(player))
                     .at(static_cast<unsigned>(action));
    if (action == Action::Interact && down && !held)
      requests_.push_back(player);
    held = down;
  }
  Direction Movement(Player player) const {
    const auto& keys = keys_.at(static_cast<unsigned>(player));
    const auto held = [&keys](Action action) {
      return keys.at(static_cast<unsigned>(action));
    };
    return {held(Action::Right) - held(Action::Left),
            held(Action::Up) - held(Action::Down)};
  }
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
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_DUALINPUT_H_
