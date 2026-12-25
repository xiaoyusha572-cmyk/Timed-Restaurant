#pragma once

#include "OrderFlow/order_flow.h"
#include <algorithm>
#include <cmath>

namespace kitchen {

// 晚补进来的订单，最多只能做到打烊。
inline double TicketSeconds(const HudOrder& order, const HudSnapshot& hud) {
  return std::min(order.remainingSeconds, hud.remainingSeconds);
}

// 只按真正送出的盘数轮换。第二句遇到凉菜就换个说法。
inline const char* ServingLine(unsigned delivered, const std::string& recipe) {
  const unsigned index = delivered ? (delivered - 1) % 4 : 0;
  if (index == 1 && recipe == "century-cucumber") return "清爽上桌，正好开胃！";
  static const char* lines[] = {
      "美味佳肴出餐啦～！", "趁热上桌，香气都飘到门口啦！",
      "这盘卖相真好，快请客人尝尝吧！", "叮！客人等的美味来啦！"};
  return lines[index];
}

// 顶栏和盖章的卡片共用这份名单。补单占了位置，旧提示也一起撤掉。
class TicketFeedback {
 public:
  struct Notice {
    OrderId id;
    double hideAt;
  };

  void Update(const HudSnapshot& hud) {
    if (hud.orders.size() < states_.size() || hud.score < score_) *this = TicketFeedback{};
    served = hud.score > score_;
    score_ = hud.score;
    unsigned active = 0, expired = 0;
    delivered = 0;
    unsigned urgent = 0;
    for (const auto& order : hud.orders) {
      if (order.status == OrderStatus::Active) {
        ++active;
        if (TicketSeconds(order, hud) <= 15) ++urgent;
      }
      if (order.status == OrderStatus::Expired) ++expired;
      if (order.status == OrderStatus::Served) ++delivered;
    }
    missed = expired > expired_;
    const auto previous = consecutive_;
    consecutive_ = served || expired < expired_ ? 0 : consecutive_ + (expired - expired_);
    expired_ = expired;
    severalMissed = previous < 2 && consecutive_ >= 2;
    const bool full = (active == kMaxOrders && urgent) || (active == kCounterSlots && urgent >= 2);
    backlog = full && !busy_ && !served && !missed;
    busy_ = full;
    if (served || missed) notices.clear();
    states_.resize(hud.orders.size(), OrderStatus::Active);
    for (const auto& order : hud.orders) {
      auto& state = states_[order.id - 1];
      if (state == order.status) continue;
      state = order.status;
      if (state == OrderStatus::Served || (state == OrderStatus::Expired && !served)) {
        notices.push_back({order.id, hud.remainingSeconds -
            (state == OrderStatus::Served ? .4 : 2.)});
      }
    }
    notices.erase(std::remove_if(notices.begin(), notices.end(), [&](const Notice& n) {
      if (hud.remainingSeconds <= n.hideAt) return true;
      const auto& old = hud.orders[n.id - 1];
      if (old.status == OrderStatus::Active || old.status == OrderStatus::Closed) return true;
      return std::any_of(hud.orders.begin(), hud.orders.end(), [&](const HudOrder& order) {
        return order.status == OrderStatus::Active && order.recipe.id == old.recipe.id;
      });
    }), notices.end());
    // 补单后只留三张可做的卡，不再插入第四张旧单。
    if (active >= kCounterSlots) notices.clear();
    else if (active + notices.size() > kMaxOrders) notices.resize(kMaxOrders - active);
  }

  bool Shows(OrderId id) const {
    return std::any_of(notices.begin(), notices.end(), [id](const Notice& n) { return n.id == id; });
  }

  std::vector<Notice> notices;
  unsigned delivered = 0;
  bool served = false, missed = false, severalMissed = false, backlog = false;
 private:
  std::vector<OrderStatus> states_;
  long long score_ = 0;
  unsigned expired_ = 0, consecutive_ = 0;
  bool busy_ = false;
};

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
