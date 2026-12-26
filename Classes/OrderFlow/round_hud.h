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
  void StoveBurned(bool burned);

 private:
  struct Ticket {
    OrderId id;
    cocos2d::Node* node;
    cocos2d::Label* seconds;
    cocos2d::LayerColor* fill;
    cocos2d::DrawNode* clock;
    cocos2d::Node* warning;
    cocos2d::Node* glow;
    OrderStatus shown;
  };
  Ticket CreateTicket(const HudOrder& order, float width);
  void MarkClosed(const Ticket& ticket, bool served);
  void ShowPage(cocos2d::Node* page, bool visible);
  void ShowNotice(const std::string& title, const std::string& line,
                  const std::string& extra = "", bool success = false);
  void NextStar();
  void DrawVolume();
  void Play(const std::string& cue);
  void StopCues();
  void SetVolume(int value);
  void ToggleMute();
  void Reset();
  void Finish(const HudSnapshot& hud);
  void ShowResult(bool skip);

  cocos2d::Node *root_, *feedbackBox_, *rail_, *pause_, *book_, *tutorial_, *result_;
  cocos2d::Node *guide_, *volumeIcon_, *resultStars_, *burnHint_;
  cocos2d::MenuItem *pauseButton_, *bookButton_, *guideButton_;
  cocos2d::Label *resultTitle_, *resultNote_;
  cocos2d::Label *timer_, *combo_, *team_, *bonus_, *feedback_, *outcome_, *stats_[3];
  cocos2d::Node* record_;
  cocos2d::Node* reward_;
  cocos2d::Label *rewardText_, *rewardLine_, *rewardExtra_;
  cocos2d::Node *shortNotice_, *longNotice_;
  float rewardLeft_ = 0;
  cocos2d::Label* breakdown_[3]{};
  TicketFeedback feedbackState_;
  std::deque<int> starsToShow_;
  cocos2d::Node* starPopup_;
  cocos2d::Label *starTitle_, *starNote_;
  float starLeft_ = 0;
  float resultDelay_ = 0;
  float messageLeft_[2]{};
  cocos2d::Label *score_[2], *hand_[2], *message_[2];
  std::function<void()> toggle_, restart_, leave_;
  std::string bestKey_;
  std::vector<Ticket> tickets_;
  bool solo_, trial_, taught_, paused_ = false, finished_ = false, resumeAfterPage_ = false;
  OrderSounds sounds_;
  float openingLeft_ = 0;
  float bonusDelay_ = 0;
  std::function<void(int)> applyVolume_;
  int volume_ = 0;
  double timeLeft_ = 0, lastReject_ = 0;
  OrderAlerts alerts_;
  int lastSecond_ = -1;
  long long lastScore_ = 0;
};

}  // namespace screen
}  // namespace kitchen
