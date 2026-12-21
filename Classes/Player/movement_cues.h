#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_MOVEMENT_CUES_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_MOVEMENT_CUES_H_

#include <array>
#include <cmath>

#include "Player/player_motion.h"

namespace kitchen {

// Observe resolved movement only. Both chefs share one footstep budget.
class MovementCues {
 public:
  enum class Sound { None, Step, Bump, Wall };

  // The stove retries every frame until the destination is free.
  bool EnteredBlockedStove(bool blocked) {
    const bool entered = blocked && !stove_blocked_;
    stove_blocked_ = blocked;
    return entered;
  }

  Sound Advance(const std::array<PlayerPosition, 2>& before,
                const std::array<PlayerPosition, 2>& after,
                const std::array<Direction, 2>& input, float dt) {
    if (!(dt > 0) || !std::isfinite(dt)) return Sound::None;
    const float x = after[1].x - after[0].x;
    const float y = after[1].y - after[0].y;
    constexpr float kTolerance = 0.01f;
    const bool touching = std::abs(x) <= kChefGapX + kTolerance &&
                          std::abs(y) <= kChefGapY + kTolerance;
    const bool approaching =
        (std::abs(x) >= kChefGapX - kTolerance &&
         (input[0].x - input[1].x) * x > 0) ||
        (std::abs(y) >= kChefGapY - kTolerance &&
         (input[0].y - input[1].y) * y > 0);
    const bool bump = touching && approaching && !bumped_;
    bumped_ = touching && (bumped_ || bump);

    cooldown_ -= dt;
    bool knock = false;
    bool step = false;
    for (unsigned i = 0; i < after.size(); ++i) {
      const float dx = after[i].x - before[i].x;
      const float dy = after[i].y - before[i].y;
      const float distance = std::sqrt(dx * dx + dy * dy);
      const bool blocked = (input[i].x && dx == 0) || (input[i].y && dy == 0);
      if (blocked && !blocked_[i] && !(touching && approaching)) knock = true;
      blocked_[i] = blocked;
      // At 80 points/s: first contact after 0.20 s, then every 0.32 s.
      constexpr float kStride = 25.6f;
      remaining_[i] = distance > 0 ? remaining_[i] - distance : 16.f;
      if (remaining_[i] <= 0) {
        remaining_[i] = kStride + std::fmod(remaining_[i], kStride);
        step = true;
      }
    }
    if (bump) return Sound::Bump;
    if (knock) return Sound::Wall;
    if (!step || cooldown_ > 0) return Sound::None;
    cooldown_ = 0.16f;
    return Sound::Step;
  }

 private:
  std::array<float, 2> remaining_{{16.f, 16.f}};
  std::array<bool, 2> blocked_{};
  bool stove_blocked_ = false;
  bool bumped_ = false;
  float cooldown_ = 0;
};

}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_MOVEMENT_CUES_H_
