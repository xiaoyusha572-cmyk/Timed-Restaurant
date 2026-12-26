#pragma once

#include <algorithm>
#include <cmath>

#include "Player/player_motion.h"

namespace kitchen {

// 每名厨师单独记录步幅和动作时间
class ChefMotion {
 public:
  void Advance(PlayerPosition before, PlayerPosition after, Direction input,
               float seconds) {
    if (!(seconds > 0) || !std::isfinite(seconds)) return;
    // 站立时轻微起伏，走动时逐渐减弱
    idle_phase_ = std::fmod(idle_phase_ + seconds, 3.f);
    const bool resting = !input.x && !input.y && reach_ <= 0 &&
                         before.x == after.x && before.y == after.y;
    idle_weight_ = std::max(0.f, std::min(1.f, idle_weight_ +
                                             (resting ? 4.f : -8.f) * seconds));
    const float dx = after.x - before.x;
    const float dy = after.y - before.y;
    // 用实际走过的距离计算抬脚幅度
    constexpr float kStride = 24.f;
    const float distance = std::hypot(dx, dy);
    travel_ = distance == 0 ? 0 : std::fmod(travel_ + distance, kStride);
    step_ = std::sin(travel_ * (6.2831853f / kStride));
    const bool blocked = (input.x && dx == 0) || (input.y && dy == 0);
    // 刚撞上时才触发动作，持续顶墙不会反复弹动
    impact_ = blocked && !blocked_ ? 0.12f : std::max(0.f, impact_ - seconds);
    blocked_ = blocked;
    reach_ = std::max(0.f, reach_ - seconds);
  }

  void Reach() { reach_ = 0.18f; }
  float breath() const {
    return idle_weight_ * (0.5f - 0.5f * std::cos(idle_phase_ * 2.0943951f));
  }
  float step() const { return step_; }
  bool touching() const { return impact_ > 0; }
  float compression() const {
    // 碰撞后先压低身体，再慢慢恢复
    return std::max(0.f, std::min((0.12f - impact_) / 0.04f,
                                  (impact_ - 0.02f) / 0.06f));
  }
  float extension() const {
    const float phase = reach_ / 0.18f;
    return 4.f * phase * (1.f - phase);
  }

 private:
  float idle_phase_ = 0;
  float idle_weight_ = 0;
  float travel_ = 0;
  float step_ = 0;
  float impact_ = 0;
  float reach_ = 0;
  bool blocked_ = false;
};

inline Cell FacingOffset(Facing facing) {
  switch (facing) {
    case Facing::Left:
      return {-1, 0};
    case Facing::Right:
      return {1, 0};
    case Facing::Up:
      return {0, 1};
    case Facing::Down:
      return {0, -1};
  }
  return {0, 0};
}

// 手持物避开方向箭头和玩家标记
inline PlayerPosition CarryPosition(PlayerPosition center, Facing facing) {
  const Cell dir = FacingOffset(facing);
  return {center.x + (dir.x ? 11.f * dir.x : 10.f),
          center.y + (dir.y ? 8.f * dir.y : -8.f)};
}

// 图集每行对应一名厨师，左右朝向共用一张侧面图
struct ChefPortrait {
  int center;
  int top;
  int seam;
  bool profile;
  bool mirror;
};

inline ChefPortrait PortraitFor(bool first, Facing facing) {
  const bool side = facing == Facing::Left || facing == Facing::Right;
  return {side ? 766 : facing == Facing::Down ? 280 : 1256,
          first ? 0 : 512, first ? 454 : 456, side, facing == Facing::Left};
}

// 高亮只表示前方有工位，能不能操作还要看工位状态
inline Cell HighlightCell(const KitchenMap& map, PlayerPosition position,
                          Facing facing) {
  const Cell lane = InteractionCell(map, position, facing);
  if (!map.StationInFront(lane, facing)) return {-1, -1};
  const Cell offset = FacingOffset(facing);
  return {lane.x + offset.x, lane.y + offset.y};
}

}
