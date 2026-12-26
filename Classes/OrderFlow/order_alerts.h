#pragma once

#include "OrderFlow/order_flow.h"
#include <algorithm>
#include <cmath>

namespace kitchen {

// 一张订单最多只能做到打烊
inline double TicketSeconds(const HudOrder& order, const HudSnapshot& hud) {
  return std::min(order.remainingSeconds, hud.remainingSeconds);
}

// 按成功出餐的次数轮换提示，凉菜要避开趁热上桌的说法
inline const char* ServingLine(unsigned delivered, const std::string& recipe) {
  const unsigned index = delivered ? (delivered - 1) % 4 : 0;
  if (index == 1 && recipe == "century-cucumber") return "清爽上桌，正好开胃！";
  static const char* lines[] = {
      "美味佳肴出餐啦～！", "趁热上桌，香气都飘到门口啦！",
      "这盘卖相真好，快请客人尝尝吧！", "叮！客人等的美味来啦！"};
  return lines[index];
}

// 顶栏和订单卡共用同一份出餐与超时记录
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
    // 成功出餐后从头计算连续超时的次数
    consecutive_ = served || expired < expired_ ? 0 : consecutive_ + (expired - expired_);
    expired_ = expired;
    severalMissed = previous < 2 && consecutive_ >= 2;
    const bool full = (active == kMaxOrders && urgent) || (active == kCounterSlots && urgent >= 2);
    // 只在订单刚开始积压时提醒一次
    backlog = full && !busy_ && !served && !missed;
    busy_ = full;
    if (served || missed) notices.clear();
    states_.resize(hud.orders.size(), OrderStatus::Active);
    for (const auto& order : hud.orders) {
      auto& state = states_[order.id - 1];
      if (state == order.status) continue;
      state = order.status;
      // 同一帧既有出餐又有超时，优先显示出餐结果
      if (state == OrderStatus::Served || (state == OrderStatus::Expired && !served)) {
        notices.push_back({order.id, hud.remainingSeconds -
            (state == OrderStatus::Served ? .4 : 2.)});
      }
    }
    notices.erase(std::remove_if(notices.begin(), notices.end(), [&](const Notice& n) {
      if (hud.remainingSeconds <= n.hideAt) return true;
      const auto& old = hud.orders[n.id - 1];
      if (old.status == OrderStatus::Active || old.status == OrderStatus::Closed) return true;
      // 同一道菜又有了新订单，就撤掉旧单的提示
      return std::any_of(hud.orders.begin(), hud.orders.end(), [&](const HudOrder& order) {
        return order.status == OrderStatus::Active && order.recipe.id == old.recipe.id;
      });
    }), notices.end());
    // 补满三张新单后，不再给旧单留位置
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
  // 只有对局在进行时才检查订单音效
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
      // 剩余时间第一次降到十五秒以内才提醒
      if (left <= 15 && left + (previous_ - hud.remainingSeconds) > 15) warning = true;
    }
    const bool missed = expired > expired_;
    previous_ = hud.remainingSeconds;
    expired_ = expired;
    announced_ = hud.orders.size();
    // 一帧只选一个提示音，最后三秒优先播放倒计时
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
}
