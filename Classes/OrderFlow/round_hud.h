#pragma once

#include <deque>
#include "OrderFlow/order_sounds.h"
#include "OrderFlow/level_scenes.h"
#include "OrderFlow/order_alerts.h"

namespace kitchen {
namespace screen {

void DrawLevelRecord(cocos2d::Node* card, const ReviewLevel& level, cocos2d::Color3B accent);

// Nodes belong to the scene. One view is shared by the frame and input callbacks.
class RoundHud {
 public:
  using Key = cocos2d::EventKeyboard::KeyCode;
  RoundHud(cocos2d::Scene* scene, const ReviewLevel& level, bool trial);
  void Bind(std::function<void()> toggle, std::function<void()> restart,
            std::function<void()> leave);
  void BindVolume(std::function<void(int)> apply);
  bool HandleKey(Key key);
  void Refresh(const HudSnapshot& hud);
  void TickFeedback(float seconds);
  void Interaction(unsigned player, const std::string& message,
                   const DeliveryResult& result, cocos2d::Vec2 exit);
  void Hand(unsigned i, const std::string& held);

 private:
  struct Ticket {
    OrderId id;
    cocos2d::Node* node;
    cocos2d::Label* seconds;
    cocos2d::LayerColor* fill;
    cocos2d::DrawNode* clock;
    cocos2d::Node* warning;
    cocos2d::Node* glow;
    double retiredAt;
  };
  Ticket CreateTicket(const HudOrder& order, float width);
  void MarkClosed(const Ticket& ticket, bool served);
  void ShowBook(bool visible);
  void Play(const std::string& cue);
  void StopCues();
  void SetVolume(int value);
  void ToggleMute();
  void Reset();
  void Finish(const HudSnapshot& hud);

  cocos2d::Node *root_, *feedbackBox_, *rail_, *pause_, *book_, *tutorial_, *result_;
  cocos2d::MenuItem *pauseButton_, *bookButton_;
  cocos2d::Label *timer_, *combo_, *team_, *bonus_, *feedback_, *outcome_, *stats_, *record_;
  cocos2d::Node* reward_;
  cocos2d::Label* rewardText_;
  float rewardLeft_ = 0;
  cocos2d::Label* breakdown_[4];
  std::deque<std::pair<std::string, cocos2d::Color3B>> pending_;
  float feedbackLeft_ = 0;
  float messageLeft_[2]{};
  cocos2d::Label *score_[2], *hand_[2], *message_[2], *keys_[2];
  std::function<void()> toggle_, restart_, leave_;
  std::string bestKey_;
  std::vector<Ticket> tickets_;
  bool trial_, taught_, paused_ = false, finished_ = false, resumeAfterBook_ = false;
  cocos2d::Label* volumeText_;
  OrderSounds sounds_;
  float bonusDelay_ = 0;
  std::function<void(int)> applyVolume_;
  int volume_ = 80;
  double timeLeft_ = 0, lastReject_ = 0;
  OrderAlerts alerts_;
  int lastSecond_ = -1;
  long long lastScore_ = 0;
};

}  // namespace screen
}  // namespace kitchen
