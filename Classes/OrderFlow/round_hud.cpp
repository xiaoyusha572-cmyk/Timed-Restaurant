#include "OrderFlow/round_hud.h"
#include "OrderFlow/kitchen_round.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace kitchen {
namespace screen {
using namespace cocos2d;
namespace {
const Color3B cocoa(91, 48, 39), brown(73, 39, 26), cream(255, 244, 219);
const Color3B red(174, 51, 39), blue(47, 93, 153), green(30, 105, 79);
const Color3B orange(179, 82, 12), peach(246, 209, 163);
constexpr float kFeedbackSeconds = 2.f;
constexpr char kVolume[] = "kitchen.order.volume";
std::string StarGoals() {
  return "1 星  " + std::to_string(kStarScores[0]) + " 分      2 星  " +
         std::to_string(kStarScores[1]) + " 分      3 星  " + std::to_string(kStarScores[2]) + " 分";
}

// 选关读分和结算存分共用同一个关卡编号。
std::string BestKey(const ReviewLevel& level) {
  return std::string("kitchen.best.five.") + level.id;
}

void Fit(Label* label, const std::string& text, float width) {
  if (label->getString() == text) return;
  label->setString(text);
  const float actual = label->getContentSize().width;
  label->setScale(actual > width ? width / actual : 1.f);
}

void Box(Node* parent, float x, float y, float w, float h, const Color3B& color, float r = 9, float opacity = 1.f) {
  auto* pen = DrawNode::create();
  parent->addChild(pen);
  Color4F ink(color);
  ink.a = opacity;
  pen->drawSolidRect({x + r, y}, {x + w - r, y + h}, ink);
  pen->drawSolidRect({x, y + r}, {x + w, y + h - r}, ink);
  for (float cx : {x + r, x + w - r})
    for (float cy : {y + r, y + h - r}) pen->drawSolidCircle({cx, cy}, r, 0, 12, ink);
}

Node* Sheet(Node* root, float w, float h, const std::string& title) {
  auto* veil = LayerColor::create(Color4B(44, 21, 18, 187), 960, 720);
  root->addChild(veil, 30);
  veil->setVisible(false);
  const float x = 480 - w / 2, y = 360 - h / 2;
  Box(veil, x - 3, y - 8, w + 6, h + 11, cocoa, 21);
  Box(veil, x, y, w, h, cream, 19);
  Text(veil, title, 29, 480, y + h - 42, cocoa);
  return veil;
}

// Small plated illustrations stay legible at either three or four tickets.
void Dish(Node* parent, const Recipe& recipe, float x, float y, float scale) {
  auto* d = DrawNode::create();
  parent->addChild(d, 1);
  d->setPosition(x, y);
  d->setScale(scale);
  auto oval = [d](float cx, float cy, float w, float h, Color3B c) {
    d->drawSolidCircle({cx, cy}, 1, 0, 24, w, h, Color4F(c));
  };
  auto stick = [d](Vec2 a, Vec2 b, float r, Color3B c) {
    d->drawSegment(a, b, r, Color4F(c));
  };
  oval(0, -5, 35, 18, {174, 125, 85});
  oval(0, -2, 35, 18, {255, 255, 247});
  oval(0, -2, 29, 13, {237, 200, 154});
  for (const auto& part : recipe.ingredients) {
    switch (part.ingredient) {
      case Ingredient::Eggplant:
        for (int i : {-1, 1}) {
          float dx = i * 9.f;
          if (recipe.ingredients.size() > 1) {
            stick({dx-16, -6}, {dx-2, 9}, 7, {89, 49, 85});
            stick({dx-15, -4}, {dx-2, 11}, 4, {248, 177, 66});
            continue;
          }
          stick({dx - 10, -6}, {dx + 9, 9}, 8, {89, 49, 85});
          stick({dx - 10, -3}, {dx + 9, 12}, 5, {248, 177, 66});
        }
        break;
      case Ingredient::Ribs:
        for (float a : {-13.f, 0.f, 13.f}) {
          if (recipe.ingredients.size() > 1 && a < 0) continue;
          float b = recipe.ingredients.size() == 1 ? a : a + 8;
          stick({b - 5, -12}, {b + 5, 14}, 3, cream);
          stick({b - 3, -7}, {b + 4, 10}, 6, {136, 46, 22});
          stick({b - 4, -4}, {b + 2, 10}, 4, {206, 85, 33});
          stick({b - 2, 5}, {b + 3, 4}, 1.2f, kGold);
        }
        break;
      case Ingredient::Kabocha:
        for (int i = -2; i <= 2; ++i) {
          Vec2 a(i * 10.f, 11.f - i * i * 2), b(i * 6.f, -9);
          stick(a, b, 6, green);
          stick(a, b + Vec2(0, 4), 5, {249, 149, 24});
          stick(a, a + Vec2(0, -7), 2, kGold);
        }
        break;
      case Ingredient::Cucumber:
        for (float a : {-20.f, -7.f, 6.f, 19.f}) {
          stick({a - 2, -6}, {a + 6, 5}, 5, green);
          stick({a - 2, -5}, {a + 5, 5}, 3, {169, 207, 82});
        }
        break;
      case Ingredient::CenturyEgg:
        for (float a : {-17.f, 0.f, 17.f}) {
          oval(a, 8, 9, 8, brown);
          oval(a, 8, 5, 5, {142, 143, 67});
        }
        break;
      default: break;
    }
  }
  for (int i = -2; i <= 2; ++i)
    oval(i * 6.f, (i % 2) * 3.f, 2.5f, 1.8f, {68, 146, 62});
}

void Pop(Node* parent, const std::string& value, float x, float y, Color3B color) {
  const int slot = static_cast<int>(x);
  if (auto* previous = parent->getChildByTag(slot)) previous->removeFromParent();
  auto* label = Text(parent, value, 19, x, y, color);
  label->setTag(slot);
  label->setLocalZOrder(5);
  label->runAction(Sequence::create(MoveBy::create(.45f, {0, 10}),
      DelayTime::create(kFeedbackSeconds), FadeOut::create(.22f), RemoveSelf::create(), nullptr));
}
}  // namespace

void DrawLevelRecord(Node* card, const ReviewLevel& level, Color3B accent) {
  const auto key = BestKey(level);
  const int best = UserDefault::getInstance()->getIntegerForKey(key.c_str(), 0);
  const auto record = best ? "最佳 " + std::to_string(best) + " 分 · " +
      std::to_string(RoundStars(best)) + " 星" : "暂无纪录";
  Text(card, record, 14, 408, 148, accent, 1);
}

RoundHud::RoundHud(Scene* scene, const ReviewLevel& level, bool trial)
    : bestKey_(BestKey(level)), trial_(trial),
      taught_(trial) {
  volume_ = UserDefault::getInstance()->getIntegerForKey(kVolume, 80);
  volume_ = std::max(0, std::min(100, volume_));
  root_ = Node::create();
  scene->addChild(root_, 15);
  Panel(root_, 0, 668, 960, 52, cocoa);
  Panel(root_, 0, 552, 960, 116, peach);
  for (int i = 0; i < 16; ++i) Panel(root_, i * 60.f, 552, 30, 116, {211, 133, 99});
  rail_ = Node::create();
  root_->addChild(rail_, 2);
  Text(root_, LevelTitle(level), 21, 23, 694, cream, 0);
  timer_ = Text(root_, " ", 27, 205, 694, kGold);
  combo_ = Text(root_, " ", 17, 465, 694, cream);
  bookButton_ = Button(root_, "菜谱 F1", 755, 695, 119, cream, [this] { ShowBook(true); });
  pauseButton_ = Button(root_, "暂停 P", 887, 695, 108, kGold, [this] { HandleKey(Key::KEY_P); });
  for (auto* b : {bookButton_, pauseButton_}) b->setScale(.86f);
  Panel(root_, 0, 0, 960, 84, cream);
  Panel(root_, 0, 82, 960, 3, peach);
  for (int i = 0; i < 2; ++i) {
    float x = i ? 645.f : 16.f;
    auto* badge = DrawNode::create();
    root_->addChild(badge);
    if (i) {
      Vec2 diamond[] = {{x+22,78},{x+44,56},{x+22,34},{x,56}};
      badge->drawSolidPoly(diamond, 4, Color4F(blue));
    } else {
      badge->drawSolidCircle({x+22,56}, 19, 0, 24, Color4F(red));
    }
    Text(root_, i ? "P2" : "P1", 15, x+22, 56, Color3B::WHITE);
    score_[i] = Text(root_, " ", 23, x+52, 57, i ? blue : red, 0);
    keys_[i] = Text(root_, " ", 14, x+298, 58, brown, 1);
    hand_[i] = Text(root_, " ", 15, x+2, 29, brown, 0);
    message_[i] = Text(root_, " ", 14, x+2, 11, green, 0);
  }
  Box(root_, 326, 6, 308, 70, {255, 225, 170});
  team_ = Text(root_, " ", 28, 480, 53, red);
  bonus_ = Text(root_, " ", 15, 480, 22, brown);

  feedbackBox_ = Node::create();
  root_->addChild(feedbackBox_, 8);
  feedbackBox_->setVisible(false);
  Box(feedbackBox_, 248, 672, 439, 44, kGold, 12);
  Box(feedbackBox_, 251, 675, 433, 38, cream, 10);
  feedback_ = Text(feedbackBox_, " ", 21, 468, 694, green);
  reward_ = Node::create();
  root_->addChild(reward_, 9);
  reward_->setPosition(480, 360);
  reward_->setVisible(false);
  Box(reward_, -142, -35, 284, 66, cocoa, 22);
  Box(reward_, -140, -29, 280, 58, kGold, 20);
  Box(reward_, -135, -24, 270, 48, cocoa, 16);
  rewardText_ = Text(reward_, " ", 30, 4, 1, kMint);
  tutorial_ = Sheet(root_, 650, 392, "开张啦！");
  Text(tutorial_, "目标任务：150 秒内合作得到 75 分，成功出餐才计分。", 20, 480, 451, brown);
  Box(tutorial_, 241, 397, 478, 37, {255, 229, 186});
  Text(tutorial_, StarGoals(), 17, 480, 416, cocoa);
  Text(tutorial_, "请按照页面上方的制作流程来制作每一道菜，", 19, 480, 371, brown);
  Text(tutorial_, "完成后将餐盘送至出餐口出餐，即可获得相应的分数。", 19, 480, 342, brown);
  Text(tutorial_, "移动：P1  WASD      P2  方向键", 17, 480, 300, cocoa);
  Text(tutorial_, "交互：P1  E      P2  /          菜谱：F1", 17, 480, 268, cocoa);
  Button(tutorial_, "跳过  Esc", 355, 215, 180, peach, [this] { HandleKey(Key::KEY_ESCAPE); });
  Button(tutorial_, "开始营业  Enter", 585, 215, 210, kGold, [this] { HandleKey(Key::KEY_ENTER); });

  pause_ = Sheet(root_, 620, 474, "已暂停");
  Text(pause_, "订单、加工、移炉和连单计时都已暂停", 19, 480, 498, green);
  Text(pause_, "P1   WASD + E      P2   方向键 + /", 17, 480, 464, brown);
  Text(pause_, "← → 调节音量     M 静音 / 恢复     F11 全屏", 16, 480, 436, brown);
  Box(pause_, 240, 347, 480, 66, {255, 229, 186});
  volumeText_ = Text(pause_, " ", 17, 262, 380, brown, 0);
  SetVolume(volume_);
  Button(pause_, "－", 465, 381, 55, cream, [this] { SetVolume(volume_ - 20); });
  Button(pause_, "＋", 532, 381, 55, cream, [this] { SetVolume(volume_ + 20); });
  Button(pause_, "静音 / 恢复", 634, 381, 122, kMint, [this] {
    ToggleMute();
  });
  Text(pause_, "星级目标    " + StarGoals(), 16, 480, 168, cocoa);
  Button(pause_, "继续游戏  P", 363, 305, 210, kGold, [this] { HandleKey(Key::KEY_P); });
  Button(pause_, "菜谱速查  F1", 597, 305, 210, kMint, [this] { ShowBook(true); });

  book_ = Sheet(root_, 804, 632, "今日菜谱");
  float y = 566;
  for (const auto& recipe : Recipes()) {
    Box(book_, 106, y - 37, 748, 73, {255, 232, 193});
    Dish(book_, recipe, 151, y, .95f);
    Text(book_, recipe.name, 17, 198, y+12, brown, 0);
    Text(book_, std::to_string(recipe.points) + " 分", 16, 198, y-13, red, 0);
    float line = y + (recipe.ingredients.size() > 1 ? 12 : 0);
    for (const auto& part : recipe.ingredients) {
      Text(book_, CookingSteps(part), 16, 356, line, brown, 0);
      line -= 24;
    }
    const bool available = CanCook(level.layout, recipe);
    Text(book_, available ? PlatingHint(recipe) : "本图无法制作", 16, 726, y, available ? green : red);
    y -= 80;
  }
  Text(book_, "双蒸菜共用一口锅，分两轮各蒸 4 秒。每份食材按箭头顺序加工。", 17, 480, 177, cocoa);
  Text(book_, "每份装盘 4 分，出餐 2 分。20 秒内连单，第二单加 5 分，第三单起每单加 10 分。", 16, 480, 147, brown);
  Button(book_, "返回  F1 / Esc", 480, 93, 224, kGold, [this] { ShowBook(false); });

  result_ = Sheet(root_, 624, 420, "本局结算");
  outcome_ = Text(result_, " ", 27, 480, 451, red);
  const Color3B colors[] = {red, blue, cocoa, green};
  for (int i = 0; i < 4; ++i)
    breakdown_[i] = Text(result_, " ", 20, 270 + 140.f * i, 387, colors[i]);
  stats_ = Text(result_, " ", 18, 480, 339, green);
  record_ = Text(result_, " ", 17, 480, 295, brown);
  for (Node* sheet : {pause_, result_}) {
    Button(sheet, "重新开始游戏  R", 363, 234, 210, peach, [this] { HandleKey(Key::KEY_R); });
    Button(sheet, trial ? "返回编辑  Esc" : "返回选关  Esc", 597, 234, 210, kMint,
           [this] { HandleKey(Key::KEY_ESCAPE); });
  }
}

void RoundHud::Bind(std::function<void()> toggle, std::function<void()> restart,
                    std::function<void()> leave) {
  toggle_ = toggle;
  restart_ = restart;
  leave_ = leave;
  if (!taught_) {
    tutorial_->setVisible(true);
    toggle_();
  }
}

void RoundHud::ShowBook(bool visible) {
  if (!taught_ || finished_ || visible == book_->isVisible()) return;
  if (visible) resumeAfterBook_ = !paused_;
  book_->setVisible(visible);
  if (resumeAfterBook_) toggle_();
  pause_->setVisible(paused_ && !visible);
  Play(visible ? "book" : "back");
}

bool RoundHud::HandleKey(Key key) {
  if (key == Key::KEY_M) {
    ToggleMute();
    return true;
  }
  if (!taught_) {
    if (key == Key::KEY_ENTER || key == Key::KEY_ESCAPE || key == Key::KEY_P) {
      taught_ = true;
      tutorial_->setVisible(false);
      toggle_();
    }
    return true;
  }
  if (book_->isVisible()) {
    if (key == Key::KEY_F1 || key == Key::KEY_ESCAPE || key == Key::KEY_P)
      ShowBook(false);
    return true;
  }
  if (key == Key::KEY_ESCAPE) { StopCues(); leave_(); }
  else if (paused_ && key == Key::KEY_LEFT_ARROW) SetVolume(volume_ - 20);
  else if (paused_ && key == Key::KEY_RIGHT_ARROW) SetVolume(volume_ + 20);
  else if (key == Key::KEY_R) {
    Reset();
    taught_ = trial_;
    restart_();
    if (!taught_) {
      tutorial_->setVisible(true);
      toggle_();
    }
  }
  else if (key == Key::KEY_F1) ShowBook(true);
  else if (key == Key::KEY_P && !finished_) {
    toggle_();
    Play(paused_ ? "pause" : "resume");
  }
  else return false;
  return true;
}

void RoundHud::Play(const std::string& cue) {
  auto channel = OrderSounds::Order;
  if (cue == "serve" || cue == "reject") channel = OrderSounds::Service;
  if (cue == "bonus") channel = OrderSounds::Reward;
  sounds_.Play(cue, volume_, channel);
}

void RoundHud::StopCues() {
  bonusDelay_ = 0;
  sounds_.Stop();
}

void RoundHud::BindVolume(std::function<void(int)> apply) {
  applyVolume_ = std::move(apply);
  applyVolume_(volume_);
}

void RoundHud::ToggleMute() {
  const int previous = UserDefault::getInstance()->getIntegerForKey("kitchen.order.previous", 80);
  SetVolume(volume_ ? 0 : (previous > 0 ? previous : 80));
}

void RoundHud::SetVolume(int value) {
  value = std::max(0, std::min(100, value));
  volumeText_->setString(value ? "游戏音量   " + std::to_string(value) + "%" : "游戏音量   已静音");
  if (volume_ == value) return;
  StopCues();
  auto* prefs = UserDefault::getInstance();
  if (!value) prefs->setIntegerForKey("kitchen.order.previous", volume_);
  volume_ = value;
  if (applyVolume_) applyVolume_(volume_);
  prefs->setIntegerForKey(kVolume, volume_);
  prefs->flush();
  Play("volume");
}

void RoundHud::Interaction(unsigned player, const std::string& message,
                           const DeliveryResult& result, Vec2 exit) {
  // 普通操作短暂提示，出餐时多留一点时间看分数。
  Fit(message_[player], message.empty() ? " " : message, 295);
  const bool rejected = result.status != DeliveryStatus::None && result.status != DeliveryStatus::Served;
  message_[player]->setColor(rejected ? red : green);
  messageLeft_[player] = result.status == DeliveryStatus::None ? 1.2f : kFeedbackSeconds;
  if (result.status == DeliveryStatus::None) return;
  if (result.status != DeliveryStatus::Served) {
    if (lastReject_ == 0 || lastReject_ - timeLeft_ >= .5) {
      lastReject_ = timeLeft_;
      Play("reject");
      for (auto& t : tickets_) {
        if (t.retiredAt >= 0 || t.node->getNumberOfRunningActions()) continue;
        t.node->runAction(Sequence::create(MoveBy::create(.06f, {-4, 0}),
            MoveBy::create(.10f, {8, 0}), MoveBy::create(.06f, {-4, 0}), nullptr));
      }
    }
    return;
  }
  Play("serve");
  if (result.bonus) bonusDelay_ = .22f;  // 等出餐声响起再补连单声。
  if (!result.playerPoints[0] || !result.playerPoints[1]) return;
  auto* flag = Node::create();
  rail_->addChild(flag, 6);
  flag->setPosition(std::max(77.f, std::min(883.f, exit.x)), exit.y - 16);
  Box(flag, -73, -15, 146, 30, green);
  auto* marks = DrawNode::create();
  flag->addChild(marks);
  marks->drawSolidCircle({-55, 0}, 8, 0, 18, Color4F(1, .5f, .38f, 1));
  Vec2 diamond[] = {{-36, 9}, {-27, 0}, {-36, -9}, {-45, 0}};
  marks->drawSolidPoly(diamond, 4, Color4F(.45f, .73f, 1, 1));
  Text(flag, "接力完成", 17, 22, 0, cream);
  flag->runAction(Sequence::create(DelayTime::create(kFeedbackSeconds), ScaleTo::create(.16f, 0),
                                 RemoveSelf::create(), nullptr));
}

void RoundHud::Reset() {
  StopCues();
  for (unsigned i = 0; i < 2; ++i) {
    messageLeft_[i] = 0;
    message_[i]->setString(" ");
  }
  alerts_ = OrderAlerts{};
  lastReject_ = 0;
  rewardLeft_ = 0;
  reward_->setVisible(false);
  pending_.clear();
  feedbackLeft_ = 0;
  feedbackBox_->setVisible(false);
  combo_->setVisible(true);
  tickets_.clear();
  rail_->removeAllChildren();
  lastScore_ = 0;
  lastSecond_ = -1;
  finished_ = false;
  result_->setVisible(false);
  rail_->setVisible(true);
}

void RoundHud::Hand(unsigned i, const std::string& held) {
  Fit(hand_[i], "手持  " + held, 295);
  Fit(keys_[i], i ? "方向键 + /" : "WASD + E", 145);
}

RoundHud::Ticket RoundHud::CreateTicket(const HudOrder& order, float width) {
  const auto& recipe = order.recipe;
  auto* card = Node::create();
  card->setContentSize({width, 100});
  rail_->addChild(card);
  Box(card, 0, -3, width, 100, cocoa);
  auto* warning = Node::create();
  card->addChild(warning);
  auto* glow = Node::create();
  warning->addChild(glow);
  for (float pad = 10; pad >= 6; --pad)
    Box(glow, -pad, -pad, width + 2*pad, 100 + 2*pad, {255, 0, 20},
        9 + pad, .045f * (11 - pad));
  Box(warning, -5, -5, width + 10, 110, {193, 0, 24}, 14);
  glow->setLocalZOrder(1);
  Box(glow, -5, -5, width + 10, 110, {255, 35, 18}, 14);
  Box(glow, -1, -1, width + 2, 102, {255, 249, 174}, 10);
  Box(card, 0, 0, width, 100, cream);
  Box(card, width-61, 74, 53, 21, kGold);
  Text(card, recipe.name, 17, 10, 84, brown, 0)->setLocalZOrder(4);
  Text(card, "+" + std::to_string(recipe.points), 16, width-35, 84, cocoa);
  Dish(card, recipe, 36, 48, .83f);
  const bool pair = recipe.ingredients.size() > 1;
  float y = pair ? 62.f : 54.f;
  for (const auto& part : recipe.ingredients) {
    auto* step = Text(card, " ", 14, 72, y, brown, 0);
    Fit(step, CookingSteps(part), width-78);
    y -= 17;
  }
  auto* hint = Text(card, " ", 13, 72, pair ? 28.f : 33.f, green, 0);
  Fit(hint, PlatingHint(recipe), width-80);
  Panel(card, 10, 8, width-85, 6, peach);
  auto* fill = LayerColor::create(Color4B(green), width-85, 6);
  fill->setIgnoreAnchorPointForPosition(false);
  fill->setAnchorPoint({0, 0});
  fill->setPosition(10, 8);
  card->addChild(fill);
  auto* seconds = Text(card, " ", 13, width-8, 11, green, 1);
  auto* clock = DrawNode::create();
  card->addChild(clock);
  clock->setPosition(width-63, 11);
  clock->drawCircle({0,0}, 6, 0, 16, false, Color4F(red));
  clock->drawSegment({0,4}, {0,0}, 1, Color4F(red));
  clock->drawSegment({0,0}, {3,-2}, 1, Color4F(red));
  return {order.id, card, seconds, fill, clock, warning, glow, -1};
}

void RoundHud::MarkClosed(const Ticket& ticket, bool served) {
  ticket.warning->setVisible(false);
  ticket.fill->setVisible(false);
  ticket.clock->setVisible(false);
  ticket.seconds->setVisible(false);
  const float w = ticket.node->getContentSize().width;
  auto* veil = Node::create();
  ticket.node->addChild(veil, 3);
  Box(veil, 0, 0, w, 100, {220, 218, 211}, 9, .48f);
  const float x = w * .5f + 12;
  if (!served) {
    const float center = w * .5f;
    Box(veil, center-37, 34, 74, 29, red, 9);
    Box(veil, center-35, 36, 70, 25, cream, 7);
    Text(veil, "已超时", 15, center, 49, red);
    return;
  }
  Box(veil, x-62, 21, 124, 43, green, 12);
  Box(veil, x-59, 24, 118, 37, cream, 9);
  Text(veil, "已出餐", 22, x+10, 43, green);
  {
    auto* tick = DrawNode::create();
    veil->addChild(tick);
    tick->drawSegment({x-48,43}, {x-42,37}, 2, Color4F(green));
    tick->drawSegment({x-42,37}, {x-31,50}, 2, Color4F(green));
  }
}

void RoundHud::TickFeedback(float seconds) {
  if (paused_) return;
  if (bonusDelay_ > 0 && (bonusDelay_ -= seconds) <= 0) Play("bonus");
  for (unsigned i = 0; i < 2; ++i) {
    if (messageLeft_[i] > 0 && (messageLeft_[i] -= seconds) <= 0)
      message_[i]->setString(" ");
  }
  if (rewardLeft_ > 0 && (rewardLeft_ -= seconds) <= 0) reward_->setVisible(false);
  if (feedbackLeft_ > 0 && (feedbackLeft_ -= seconds) > 0) return;
  feedbackBox_->setVisible(!pending_.empty());
  combo_->setVisible(pending_.empty());
  if (pending_.empty()) return;
  Fit(feedback_, pending_.front().first, 415);
  feedback_->setColor(pending_.front().second);
  if (pending_.front().second == red) feedback_->setScale(.78f);
  pending_.pop_front();
  feedbackLeft_ = kFeedbackSeconds;
}

void RoundHud::Refresh(const HudSnapshot& hud) {
  if (finished_) return;
  if (!paused_ && hud.status == RoundStatus::Paused) StopCues();
  paused_ = hud.status == RoundStatus::Paused;
  timeLeft_ = hud.remainingSeconds;
  if (taught_) {
    if (const auto* cue = alerts_.Update(hud)) Play(cue);
  }
  pause_->setVisible(taught_ && paused_ && !book_->isVisible());
  for (auto* button : {pauseButton_, bookButton_})
    button->setEnabled(hud.status == RoundStatus::Running);
  const int sec = static_cast<int>(std::ceil(hud.remainingSeconds));
  if (sec != lastSecond_) {
    lastSecond_ = sec;
    char time[20];
    std::snprintf(time, sizeof(time), "%02d:%02d", sec/60, sec%60);
    timer_->setString(time);
    timer_->setColor(sec <= 10 ? Color3B(255, 136, 126) :
                     sec <= 30 ? Color3B(255, 177, 79) : kGold);
    if (sec <= 3 && sec > 0)
      timer_->runAction(Sequence::create(ScaleTo::create(.1f, 1.14f), ScaleTo::create(.2f, 1), nullptr));
  }
  Fit(combo_, hud.streak ? "连单 × " + std::to_string(hud.streak) + "    " +
      std::to_string(static_cast<int>(std::ceil(hud.streakSeconds))) +
      " 秒内再交一单  +" + (hud.streak == 1 ? "5" : "10") :
      "20 秒内连续出餐，第二单 +5", 360);
  Fit(team_, "团队  " + std::to_string(hud.score) + " / " + std::to_string(hud.targetScore), 284);
  Fit(bonus_, "累计连单奖 " + std::to_string(hud.bonusTotal) + " 分", 280);
  for (int i = 0; i < 2; ++i)
    Fit(score_[i], std::to_string(hud.playerPoints[i]) + " 分", 105);
  if (hud.score > lastScore_) {
    const auto& delivery = hud.lastDelivery;
    // 每次出餐都在中间提示，连单时把额外奖励放在第二行。
    if (delivery.status == DeliveryStatus::Served) {
      std::string message = "出餐成功  +" + std::to_string(delivery.points) + " 分";
      if (delivery.bonus > 0) {
        message += "\n连单 ×" + std::to_string(hud.streak) + "  额外 +" +
                   std::to_string(delivery.bonus) + " 分";
      }
      rewardText_->setAlignment(TextHAlignment::CENTER);
      rewardText_->setString(message);
      const auto size = rewardText_->getContentSize();
      rewardText_->setScale(std::min(1.f, std::min(254.f / size.width, 46.f / size.height)));
      reward_->stopAllActions();
      reward_->setScale(.75f);
      reward_->setVisible(true);
      reward_->runAction(EaseBackOut::create(ScaleTo::create(.18f, 1.f)));
      rewardLeft_ = kFeedbackSeconds;
    }
    for (int i = 0; i < 2; ++i)
      if (delivery.playerPoints[i])
        Pop(rail_, "+" + std::to_string(delivery.playerPoints[i]), i ? 777.f : 144.f, 60, green);
    Pop(rail_, "+" + std::to_string(hud.score-lastScore_), 604, 52, red);
    lastScore_ = hud.score;
  }
  if (hud.status == RoundStatus::Finished) {
    Finish(hud);
    return;
  }

  // 先给在做的订单留位置。新单补进来时，旧卡不能把四张卡挤成五张。
  auto ticketFor = [&](OrderId id) {
    return std::find_if(tickets_.begin(), tickets_.end(),
        [id](const Ticket& t) { return t.id == id; });
  };
  unsigned visible = static_cast<unsigned>(std::count_if(hud.orders.begin(), hud.orders.end(),
      [](const HudOrder& order) { return order.status == OrderStatus::Active; }));
  for (const auto& order : hud.orders) {
    if (order.status == OrderStatus::Active) continue;
    auto found = ticketFor(order.id);
    if (found == tickets_.end()) continue;
    const bool served = order.status == OrderStatus::Served;
    if (found->retiredAt < 0) {
      found->retiredAt = timeLeft_;
      MarkClosed(*found, served);
      if (served) {
        pending_.emplace_back("成功出餐  " + order.recipe.name + "  " +
                              std::to_string(order.recipe.points) + " 分", green);
      } else {
        pending_.emplace_back("已超时  " + order.recipe.name, red);
      }
    }
    if (visible < kMaxOrders && found->retiredAt - timeLeft_ < (served ? .4 : kFeedbackSeconds)) {
      ++visible;
      continue;
    }
    found->node->removeFromParent();
    tickets_.erase(found);
  }
  const float pitch = 936.f / std::max(3u, visible);
  const float width = std::max(224.f, pitch - 10);
  unsigned pos = 0;
  for (const auto& order : hud.orders) {
    auto found = ticketFor(order.id);
    if (order.status != OrderStatus::Active && found == tickets_.end()) continue;
    const Vec2 dest(17 + pitch * pos++, 560);
    if (found != tickets_.end() && found->node->getContentSize().width != width) {
      found->node->removeFromParent();
      const double retiredAt = found->retiredAt;
      *found = CreateTicket(order, width);
      found->retiredAt = retiredAt;
      if (retiredAt >= 0) MarkClosed(*found, order.status == OrderStatus::Served);
      found->node->setPosition(dest);
    }
    if (found == tickets_.end()) {
      tickets_.push_back(CreateTicket(order, width));
      found = tickets_.end() - 1;
      found->node->setPosition(dest + Vec2(0, 34));
    }
    auto& ticket = *found;
    ticket.node->setScaleX((pitch - 10) / width);
    if (ticket.node->getPosition() != dest && !ticket.node->getNumberOfRunningActions())
      ticket.node->runAction(MoveTo::create(.2f, dest));
    if (ticket.retiredAt >= 0) continue;
    const double left = TicketSeconds(order, hud);
    const float ratio = static_cast<float>(left / order.timeLimit);
    const Color3B tint = ratio <= .1f ? red : ratio <= .3f ? orange : green;
    ticket.fill->setScaleX(ratio);
    ticket.fill->setColor(tint);
    ticket.clock->setVisible(ratio <= .1f);
    ticket.warning->setVisible(left <= 15);
    ticket.glow->setVisible(left > 3 || std::fmod(3 - left, .5) < .25);
    ticket.seconds->setColor(tint);
    Fit(ticket.seconds, std::to_string(static_cast<int>(std::ceil(left))) + " 秒", 47);
  }
}

void RoundHud::Finish(const HudSnapshot& hud) {
  finished_ = true;
  reward_->setVisible(false);
  StopCues();
  Play("close");
  result_->setVisible(true);
  rail_->setVisible(false);
  const int total = static_cast<int>(hud.score);
  int served = 0, expired = 0;
  for (const auto& order : hud.orders) {
    if (order.status == OrderStatus::Served) ++served;
    if (order.status == OrderStatus::Expired) ++expired;
  }
  const int stars = RoundStars(total);
  std::string goal = hud.targetReached ? std::to_string(stars) + " 星达标" :
      "还差 " + std::to_string(hud.targetScore - total) + " 分达标";
  if (hud.targetReached && stars < 3)
    goal += " · 距下一星差 " + std::to_string(kStarScores[stars] - total) + " 分";
  outcome_->setColor(hud.targetReached ? green : red);
  Fit(outcome_, "团队 " + std::to_string(total) + " 分    " + goal, 570);
  Fit(breakdown_[0], "P1 贡献 " + std::to_string(hud.playerPoints[0]), 132);
  Fit(breakdown_[1], "P2 贡献 " + std::to_string(hud.playerPoints[1]), 132);
  Fit(breakdown_[2], "连单奖 " + std::to_string(hud.bonusTotal), 132);
  Fit(breakdown_[3], "合计 " + std::to_string(total), 132);
  Fit(stats_, "交付 " + std::to_string(served) + " 单    超时 " + std::to_string(expired) +
      " 单    最高 " + std::to_string(hud.bestStreak) + " 连单", 565);
  if (trial_) {
    record_->setString("编辑器试玩 · 不计入本机最佳");
  } else {
    auto* prefs = UserDefault::getInstance();
    const int best = prefs->getIntegerForKey(bestKey_.c_str(), 0);
    if (total > best) {
      prefs->setIntegerForKey(bestKey_.c_str(), total);
      prefs->flush();
    }
    record_->setString(std::string(total > best ? "刷新本关纪录！  " : "本关最佳  ") +
                       std::to_string(std::max(best, total)) + " 分");
  }
}
}  // namespace screen
}  // namespace kitchen
