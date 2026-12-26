#pragma once

#include <array>
#include <cmath>

#include "Player/player_motion.h"

namespace kitchen {

// 按实际移动距离播放脚步声，原地按方向键不会响
class MovementCues {
 public:
  enum class Sound { None, Step, Bump, Wall };

  // 移炉受阻时只提醒一次，后续重试不重复播放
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
    constexpr float kContact = kChefGapX + 0.01f;
    const float normal_y = std::copysign(ChefCapOffset(y), y);
    // 两人刚碰到并且还在靠近时才播放碰撞声
    const bool touching = x * x + normal_y * normal_y <= kContact * kContact;
    const bool approaching = (input[0].x - input[1].x) * x +
                             (input[0].y - input[1].y) * normal_y > 0;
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
      // 第一步走满 16 个单位后响，之后按步幅播放
      constexpr float kStride = 25.6f;
      remaining_[i] = distance > 0 ? remaining_[i] - distance : 16.f;
      if (remaining_[i] <= 0) {
        remaining_[i] = kStride + std::fmod(remaining_[i], kStride);
        step = true;
      }
    }
    // 同一帧发生碰撞时先播碰撞声
    if (bump) return Sound::Bump;
    if (knock) return Sound::Wall;
    // 两人共用脚步声的间隔，防止声音挤在一起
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

}
