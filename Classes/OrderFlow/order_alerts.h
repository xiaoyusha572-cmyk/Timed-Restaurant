#pragma once

#include "OrderFlow/order_flow.h"
#include <algorithm>
#include <cmath>

namespace kitchen {

// 晚补进来的订单，最多只能做到打烊。
inline double TicketSeconds(const HudOrder& order, const HudSnapshot& hud) {
  return std::min(order.remainingSeconds, hud.remainingSeconds);
}

class OrderAlerts {
 public:
  // 只看实际走过的局内时间，暂停、换卡片大小都不会重复响。
  const char* Update(const HudSnapshot& hud) {
    if (hud.status != RoundStatus::Running) return nullptr;
    const int sec = static_cast<int>(std::ceil(hud.remainingSeconds));
    const bool tick = sec > 0 && sec <= 3 && sec != second_;
    second_ = sec;
    const bool added = hud.orders.size() > announced_;
    std::size_t expired = 0;
    bool warning = false;
    for (const auto& order : hud.orders) {
      if (order.status == OrderStatus::Expired) ++expired;
      if (order.status != OrderStatus::Active || order.id > announced_) continue;
      const double left = TicketSeconds(order, hud);
      if (left <= 15 && left + (previous_ - hud.remainingSeconds) > 15) warning = true;
    }
    const bool missed = expired > expired_;
    previous_ = hud.remainingSeconds;
    expired_ = expired;
    announced_ = hud.orders.size();
    // 同一帧多张单只响一次，最后三秒优先听全局倒计时。
    if (tick) return "tick";
    if (sec <= 3) return nullptr;
    if (missed) return "expired";
    if (warning && (lastWarning_ < 0 || lastWarning_ - previous_ >= 1.5)) {
      lastWarning_ = previous_;
      return "warning";
    }
    return added ? "new" : nullptr;
  }

 private:
  std::size_t announced_ = 0, expired_ = 0;
  double previous_ = 0, lastWarning_ = -1;
  int second_ = -1;
};
}  // namespace kitchen
