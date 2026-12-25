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
const char* const starNames[] = {"", "一星", "二星", "三星"};
const Color3B biscuit(255, 229, 186);

// 选关读分和结算存分共用同一个关卡编号。
std::string BestKey(const ReviewLevel& level) {
  return std::string(level.solo ? "kitchen.best.solo." : "kitchen.best.five.") + level.id;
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

Node* Sheet(Node* root, float w, float h, const std::string& title, float titleSize = 29) {
  auto* veil = LayerColor::create(Color4B(44, 21, 18, 187), 960, 720);
  root->addChild(veil, 30);
  veil->setVisible(false);
  const float x = 480 - w / 2, y = 360 - h / 2;
  Box(veil, x - 3, y - 8, w + 6, h + 11, cocoa, 21);
  Box(veil, x, y, w, h, cream, 19);
  if (!title.empty()) Text(veil, title, titleSize, 480, y + h - 42, cocoa);
  return veil;
}

void ChefPortrait(Node* parent, bool second, float x, float y, float size) {
  auto* texture = Director::getInstance()->getTextureCache()->addImage("atelier/portraits.png");
  if (!texture) return;
  const auto sheet = texture->getContentSize();
  const float w = sheet.width / 3, h = sheet.height / 2;
  auto* chef = Sprite::createWithTexture(texture, Rect(0, second ? h : 0, w, h));
  chef->setPosition(x, y);
  chef->setScale(size / w, size / h);
  parent->addChild(chef, 2);
}

Label* Emphasis(Node* parent, const std::string& value, float size, float x, float y,
                const Color3B& color) {
  auto* text = Text(parent, value, size, x, y, color);
  text->enableBold();
  return text;
}

// 三个弹窗共用一块店招，暂停时缩短面板，给四个按钮留够位置。
Node* ShopPanel(Node* root, bool compact, bool night, const std::string& title,
                Label** heading = nullptr) {
  auto* pane = LayerColor::create(Color4B(45, 21, 19, 157), 960, 720);
  root->addChild(pane, 30);
  pane->setVisible(false);
  const float w = compact ? 514.f : 636.f, h = compact ? 234.f : 454.f;
  const float left = 480 - w/2, bottom = 360 - h/2, top = bottom + h;
  const Color3B trim = night ? Color3B(67,46,71) : cocoa;
  Box(pane, left-6, bottom-12, w+12, h+14, trim, 24);
  Box(pane, left-3, bottom-4, w+6, h+7, {193,120,72}, 22);
  Box(pane, left, bottom, w, h, {255,246,222}, 20);
  auto* edge = DrawNode::create();
  pane->addChild(edge);
  for (float side : {-1.f, 1.f}) {
    for (float y : {bottom+16, top-16}) {
      const float x = 480 + side*(w/2-16);
      edge->drawDot({x,y}, 3, Color4F(orange));
      edge->drawDot({x,y+1}, 2, Color4F(kGold));
    }
    for (int i = 0; i < (compact ? 6 : 9); ++i) {
      const float x = 480 + side*(147+i*16);
      const Color4F tint(i%2 ? Color3B(255,213,172) : Color3B(230,139,109));
      edge->drawSolidRect({x-8,top-12}, {x+8,top}, tint);
      edge->drawSolidCircle({x,top-12}, 8, 0, 16, tint);
    }
    Text(pane, "★", 18, 480+side*102, top-6, kGold);
  }
  Box(pane, 347, top-39, 266, 62, trim, 15);
  Box(pane, 350, top-34, 260, 56, {225,155,80}, 13);
  Box(pane, 353, top-31, 254, 50, trim, 11);
  auto* label = Emphasis(pane, title, 26, 480, top-5, cream);
  if (heading) *heading = label;
  return pane;
}

void Cutlery(Node* pane) {
  auto* pen = DrawNode::create();
  pane->addChild(pen, 1);
  const Color4F copper(0.72f,.36f,.16f,1.f), gold(.91f,.65f,.33f,1.f);
  for (float side : {-1.f, 1.f}) {
    const float x = 480+side*170;
    auto line = [&](float u, float v, float a, float b) {
      pen->drawSegment({x+side*u,423+v}, {x+side*a,423+b}, 1.45f, copper);
    };
    line(-10,-12,6,5);
    line(10,-12,-7,5);
    for (float d : {-3.f,0.f,3.f}) line(5+d,4-d,12+d,11-d);
    line(2,7,8,1);
    for (int j = -2; j <= 2; ++j)
      pen->drawDot({x+side*(-9+j*.9f),431-j*.9f}, 4.6f, copper);
    for (float i : {-1.f,1.f}) {
      pen->drawSegment({x+22*i,423}, {x+47*i,423}, .8f, gold);
      pen->drawDot({x+52*i,423}, 1.6f, copper);
    }
  }
}

void StarRow(Node* parent, float y, int earned) {
  for (int i = 1; i <= 3; ++i) {
    const float x = 480 + (i - 2) * 168.f;
    const Color3B ink = earned == 0 || i <= earned ? cocoa : Color3B(138, 105, 87);
    Text(parent, std::string(starNames[i]) + "  " + std::to_string(kStarScores[i-1]) + " 分",
         17, x + 12, y, ink);
    auto* star = DrawNode::create();
    parent->addChild(star, 1);
    star->setPosition(x - 55, y);
    const Color4F fill(i <= earned ? kGold : Color3B(188, 112, 44));
    for (int n = 0; n < 5; ++n) {
      const float a = n * 1.256637f;
      star->drawTriangle({11 * std::sin(a), 11 * std::cos(a)},
                         {4.6f * std::sin(a-.63f), 4.6f * std::cos(a-.63f)},
                         {4.6f * std::sin(a+.63f), 4.6f * std::cos(a+.63f)}, fill);
    }
    star->drawSolidCircle({0,0}, 4.5f, 0, 12, fill);
  }
}

void Controls(Node* page, float y, bool solo) {
  if (solo) {
    Text(page, "P1    WASD 移动       E 交互", 18, 480, y-30, brown);
    return;
  }
  const float columns[] = {315, 480, 645};
  const char* rows[][3] = {{"角色", "移动方式", "交互方式"},
                           {"P1", "W A S D", "E"}, {"P2", "方向键", "/"}};
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col)
      Text(page, rows[row][col], row ? 18.f : 16.f, columns[col], y - 30.f * row,
           row && !col ? (row == 1 ? red : blue) : brown);
  }
  Panel(page, 244, y - 16, 472, 1, {210, 168, 124});
}

// 订单和菜谱取同一格成品图。还没定稿的双蒸菜先用原来的示意图。
void Dish(Node* parent, const Recipe& recipe, float x, float y, float scale) {
  const int tile = recipe.id == "honey-ribs" ? 0 : recipe.id == "garlic-eggplant" ? 1 :
                   recipe.id == "steamed-kabocha" ? 2 : -1;
  Sprite* image = nullptr;
  if (tile >= 0) {
    auto* texture = Director::getInstance()->getTextureCache()->addImage("food_art/plated.png");
    if (texture) {
      const float unit = texture->getContentSize().width / 768.f;
      image = Sprite::createWithTexture(texture,
          Rect((256 * tile + 5) * unit, 41 * unit, 246 * unit, 195 * unit));
    }
  } else if (recipe.id == "century-cucumber") {
    image = Sprite::create("OrderCues/century-cucumber.png");
  }
  if (image) {
    image->setPosition(x, y);
    image->setScale(72.f * scale / image->getContentSize().width);
    parent->addChild(image, 1);
    return;
  }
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
      std::to_string(RoundStars(best)) + " 星" : "暂无记录";
  Text(card, record, 14, 408, 148, accent, 1.f);
}

RoundHud::RoundHud(Scene* scene, const ReviewLevel& level, bool trial)
    : bestKey_(BestKey(level)), solo_(level.solo), trial_(trial),
      taught_(trial) {
  root_ = Node::create();
  scene->addChild(root_, 15);
  Panel(root_, 0, 668, 960, 52, cocoa);
  Panel(root_, 0, 552, 960, 116, peach);
  for (int i = 0; i < 16; ++i) Panel(root_, i * 60.f, 552, 30, 116, {211, 133, 99});
  rail_ = Node::create();
  root_->addChild(rail_, 2);
  Text(root_, LevelTitle(level), 21, 23, 694, cream, 0);
  timer_ = Text(root_, " ", 26, 176, 694, kGold);
  combo_ = Text(root_, " ", 16, 391, 694, cream);
  bookButton_ = Button(root_, "菜谱 F1", 604, 695, 114, cream, [this] { HandleKey(Key::KEY_F1); });
  guideButton_ = Button(root_, "指南 F2", 703, 695, 114, kMint, [this] { HandleKey(Key::KEY_F2); });
  pauseButton_ = Button(root_, "暂停 P", 797, 695, 102, kGold, [this] { HandleKey(Key::KEY_P); });
  for (auto* b : {bookButton_, guideButton_, pauseButton_}) b->setScale(.76f);

  // 三个按键的点击范围和图标同宽。打开指南也能直接试音量。
  auto soundKey = [this](float x, float y, float w, float h, std::function<void()> action) {
    auto* key = MenuItem::create([action](Ref*) { action(); });
    key->setContentSize({w, h});
    Box(key, 0, 0, w, h, cream, 5);
    auto* menu = Menu::createWithItem(key);
    menu->setPosition(x, y);
    root_->addChild(menu, 32);
    return key;
  };
  volumeIcon_ = Node::create();
  soundKey(872, 694, 40, 40, [this] { ToggleMute(); })->addChild(volumeIcon_, 1);
  for (int dir : {1, -1}) {
    auto* key = soundKey(919, 694.f + 11*dir, 40, 18, [this, dir] { SetVolume(volume_ + 20*dir); });
    Panel(key, 14, 8, 12, 2, cocoa);
    if (dir > 0) Panel(key, 19, 3, 2, 12, cocoa);
  }
  Panel(root_, 0, 0, 960, 84, cream);
  Panel(root_, 0, 82, 960, 3, peach);
  for (int i = 0; i < 2; ++i) {
    if (solo_ && i == 1) break;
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
    // 按键贴着玩家标记，右边给分数和加分动画留位置。
    Text(root_, i ? "方向键 + /" : "WASD + E", 15, x+52, 56, brown, 0);
    score_[i] = Text(root_, " ", 23, x+152, 57, i ? blue : red, 0);
    hand_[i] = Text(root_, " ", 15, x+2, 29, brown, 0);
    message_[i] = Text(root_, " ", 14, x+2, 11, green, 0);
  }
  if (solo_) {
    Text(root_, "单人模式", 18, 794, 56, green);
    Text(root_, "F1 菜谱     F2 指南     P 暂停", 15, 794, 27, brown);
  }
  Box(root_, 326, 6, 308, 70, {255, 225, 170});
  team_ = Text(root_, " ", 28, 480, 53, red);
  bonus_ = Text(root_, " ", 15, 480, 22, brown);

  feedbackBox_ = Node::create();
  root_->addChild(feedbackBox_, 8);
  feedbackBox_->setVisible(false);
  Box(feedbackBox_, 226, 674, 330, 40, kGold, 10);
  Box(feedbackBox_, 228, 676, 326, 36, cream, 9);
  feedback_ = Text(feedbackBox_, " ", 16, 391, 694, green);
  burnHint_ = Node::create();
  root_->addChild(burnHint_, 7);
  Box(burnHint_, 344, 504, 272, 32, cocoa);
  Text(burnHint_, "哎呀，烤焦了，太可惜啦！", 16, 480, 520, kGold);
  burnHint_->setVisible(false);
  reward_ = Node::create();
  root_->addChild(reward_, 9);
  reward_->setPosition(480, 360);
  reward_->setVisible(false);
  shortNotice_ = Node::create();
  longNotice_ = Node::create();
  for (auto* frame : {shortNotice_, longNotice_}) {
    const float half = frame == shortNotice_ ? 37.f : 49.f;
    reward_->addChild(frame);
    Box(frame, -167, -half-4, 334, half*2+6, cocoa, 19);
    Box(frame, -165, -half, 330, half*2, kGold, 17);
    Box(frame, -162, -half+3, 324, half*2-6, cocoa, 15);
  }
  rewardText_ = Text(reward_, " ", 24, 0, 12, kMint);
  rewardLine_ = Text(reward_, " ", 16, 0, -14, cream);
  rewardExtra_ = Text(reward_, " ", 15, 0, -27, kGold);
  starPopup_ = Node::create();
  root_->addChild(starPopup_, 10);
  starPopup_->setPosition(480, 451);
  starPopup_->setVisible(false);
  Box(starPopup_, -143, -34, 286, 68, cocoa, 18);
  Box(starPopup_, -140, -30, 280, 62, kGold, 16);
  starTitle_ = Text(starPopup_, " ", 22, 0, 13, brown);
  starNote_ = Text(starPopup_, " ", 16, 0, -13, cocoa);
  const bool night = std::string(level.id) == "corridors";
  tutorial_ = ShopPanel(root_, false, night, "开张啦！");
  Box(tutorial_, 199, 421, 562, 114, {255,225,158}, 16);
  constexpr float ruleSize = 30;
  Emphasis(tutorial_, "按上方制作流程做菜", ruleSize, 480, 501, cocoa);
  Emphasis(tutorial_, "完成后将餐盘送到出餐口", ruleSize, 480, 456, cocoa);
  Text(tutorial_, "出餐越多，得分越高哦～达标即可点亮星星！", 16, 480, 396, green);
  for (int i = 0; i < 3; ++i) {
    const float x = 480+(i-1)*163.f;
    for (int j = 0; j <= i; ++j)
      Text(tutorial_, "★", 22, x-36+(j-i*.5f)*18, 359, orange);
    Emphasis(tutorial_, std::to_string(kStarScores[i]) + " 分", 18, x+22, 359, cocoa);
  }
  Panel(tutorial_, 218, 331, 524, 1, {224,184,131});
  for (int i = 0; i < (solo_ ? 1 : 2); ++i) {
    const float x = solo_ ? 465.f : (i ? 612.f : 342.f);
    ChefPortrait(tutorial_, i == 1, x-90, 291, 63);
    Text(tutorial_, i ? "P2：方向键移动    / 交互" : "P1：WASD 移动    E 交互",
         15, x+33, 291, i ? blue : red);
  }
  Text(tutorial_, std::string(solo_ ? "每局 180 秒" : "每局 150 秒") +
       "     F1 菜谱     F2 指南     M 开关声音", 15, 480, 241, cocoa);
  Button(tutorial_, "跳过  Esc", 360, 186, 192, peach, [this] { HandleKey(Key::KEY_ESCAPE); });
  Button(tutorial_, "开始营业  Enter", 596, 186, 216, kGold, [this] { HandleKey(Key::KEY_ENTER); });

  guide_ = Sheet(root_, 652, 526, "后厨指南");
  Box(guide_, 190, 405, 580, 145, biscuit);
  Text(guide_, "营业规则", 19, 480, 529, cocoa);
  Text(guide_, std::string(solo_ ? "180" : "150") + " 秒内按上方订单做菜，装盘后送到出餐口才计分。", 16, 480, 497, brown);
  Text(guide_, "20 秒内连续出餐，第二单加 5 分，第三单起每单加 10 分。", 16, 480, 470, brown);
  StarRow(guide_, 432, 0);
  Box(guide_, 190, 271, 580, 122, {230, 241, 211});
  Controls(guide_, 370, solo_);
  Text(guide_, "F1 菜谱     P 暂停 / 继续     R 重新开始游戏     F11 全屏", 15, 480, 287, brown);
  Box(guide_, 190, 179, 580, 77, {255, 222, 207});
  Text(guide_, "点右上角喇叭或按 M 开关声音，点 ＋ / － 每次调 20%。", 16, 480, 230, brown);
  Text(guide_, "暂停时也可按左右方向键调音量。", 15, 480, 203, brown);
  Button(guide_, "返回  F2 / Esc", 480, 134, 200, kGold, [this] { ShowPage(guide_, false); });
  DrawVolume();

  pause_ = ShopPanel(root_, true, night, "已暂停");
  Cutlery(pause_);
  Button(pause_, "继续游戏  P", 366, 374, 208, kGold, [this] { HandleKey(Key::KEY_P); });
  Button(pause_, "菜谱速查  F1", 594, 374, 208, kMint, [this] { ShowPage(book_, true); });

  book_ = Sheet(root_, 804, 610, "今日菜谱");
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
  Text(book_, "请按食材顺序加工", 17, 480, 177, cocoa);
  Text(book_, "每份装盘 4 分，出餐 2 分。20 秒内连单，第二单加 5 分，第三单起每单加 10 分。", 16, 480, 147, brown);
  Button(book_, "返回  F1 / Esc", 480, 93, 224, kGold, [this] { ShowPage(book_, false); });

  result_ = ShopPanel(root_, false, night, " ", &resultTitle_);
  resultStars_ = Node::create();
  result_->addChild(resultStars_, 2);
  resultNote_ = Text(result_, " ", 16, 480, 442, green);
  for (int i = 0; i < 3; ++i)
    stats_[i] = Text(result_, " ", 18, 307 + 173.f*i, 394, cocoa);
  for (float x : {393.f, 567.f}) Panel(result_, x, 386, 1, 18, {209,169,111});
  Box(result_, 209, 294, 542, 71, {255,224,157}, 13);
  record_ = Node::create();
  result_->addChild(record_, 1);
  record_->setPosition(385, 329);
  Box(record_, -56, -16, 112, 33, red, 10);
  Emphasis(record_, trial ? "试玩不存分" : "刷新纪录！", 17, 0, 0, cream);
  outcome_ = Emphasis(result_, " ", 29, 480, 329, cocoa);
  ChefPortrait(result_, false, solo_ ? 323.f : 253.f, 254, 58);
  if (!solo_) ChefPortrait(result_, true, 436, 254, 58);
  breakdown_[0] = Text(result_, " ", 17, solo_ ? 400.f : 327.f, 254, red);
  if (!solo_) breakdown_[1] = Text(result_, " ", 17, 510, 254, blue);
  breakdown_[2] = Text(result_, " ", 17, solo_ ? 580.f : 668.f, 254, cocoa);
  for (Node* sheet : {pause_, result_}) {
    const bool compact = sheet == pause_;
    const float row = compact ? 301.f : 184.f;
    const float width = compact ? 208.f : 214.f;
    Button(sheet, "重新开始游戏  R", compact ? 366.f : 360.f, row, width, peach,
           [this] { HandleKey(Key::KEY_R); });
    Button(sheet, trial ? "返回编辑  Esc" : "返回选关  Esc", compact ? 594.f : 600.f,
           row, width, kMint, [this] { HandleKey(Key::KEY_ESCAPE); });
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

void RoundHud::ShowPage(Node* page, bool visible) {
  if (!taught_ || finished_ || visible == page->isVisible()) return;
  if (visible) resumeAfterPage_ = !paused_;
  page->setVisible(visible);
  if (resumeAfterPage_) toggle_();
  pause_->setVisible(paused_ && !visible);
  Play(visible ? "book" : "back");
}

bool RoundHud::HandleKey(Key key) {
  if (finished_ && key == Key::KEY_ENTER) {
    ShowResult(true);
    return true;
  }
  if (key == Key::KEY_M) {
    ToggleMute();
    return true;
  }
  if (!taught_) {
    if (key == Key::KEY_ENTER || key == Key::KEY_ESCAPE || key == Key::KEY_P) {
      taught_ = true;
      tutorial_->setVisible(false);
      if (volume_ > 0) {
        Play("open");
        openingLeft_ = 2.f;
      }
      toggle_();
    }
    return true;
  }
  if (book_->isVisible() || guide_->isVisible()) {
    const bool guide = guide_->isVisible();
    if (key == Key::KEY_ESCAPE || key == Key::KEY_P || key == (guide ? Key::KEY_F2 : Key::KEY_F1))
      ShowPage(guide ? guide_ : book_, false);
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
  else if (key == Key::KEY_F1) ShowPage(book_, true);
  else if (key == Key::KEY_F2) ShowPage(guide_, true);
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
  if (cue == "bonus" || cue == "first_star" || cue == "star") channel = OrderSounds::Reward;
  sounds_.Play(cue, volume_, channel);
}

void RoundHud::StopCues() {
  openingLeft_ = 0;
  bonusDelay_ = 0;
  sounds_.Stop();
}

void RoundHud::BindVolume(std::function<void(int)> apply) {
  applyVolume_ = std::move(apply);
  applyVolume_(volume_);
}

void RoundHud::DrawVolume() {
  volumeIcon_->removeAllChildren();
  auto* pen = DrawNode::create();
  volumeIcon_->addChild(pen);
  const Color4F ink = Color4F::BLACK;
  pen->drawSolidRect({5,15}, {12,25}, ink);
  Vec2 speaker[] = {{11,15},{20,8},{20,32},{11,25}};
  pen->drawSolidPoly(speaker, 4, ink);
  for (float radius : {8.f, 13.f, 18.f}) {
    auto point = [radius](int k) {
      return Vec2(17 + radius * std::cos(k*.16f), 20 + radius * std::sin(k*.16f));
    };
    for (int k = -4; k < 4; ++k)
      pen->drawSegment(point(k), point(k + 1), 1.25f, ink);
  }
  if (!volume_) {
    pen->drawSegment({8,7}, {33,33}, 3.2f, Color4F(cream));
    pen->drawSegment({8,7}, {33,33}, 1.7f, ink);
  } else {
    for (int i = 0; i < 5; ++i) {
      pen->drawSolidRect({6.f+6*i, 3}, {10.f+6*i, 5}, Color4F(i*20 < volume_ ? green : peach));
    }
  }
}

void RoundHud::ToggleMute() {
  const int previous = UserDefault::getInstance()->getIntegerForKey("kitchen.order.previous", 80);
  SetVolume(volume_ ? 0 : (previous > 0 ? previous : 80));
}

void RoundHud::SetVolume(int value) {
  value = std::max(0, std::min(100, value));
  if (volume_ == value) return;
  StopCues();
  // 新开一局先静音，只记住点喇叭时要恢复到哪一档。
  if (value) {
    auto* prefs = UserDefault::getInstance();
    prefs->setIntegerForKey("kitchen.order.previous", value);
    prefs->flush();
  }
  volume_ = value;
  DrawVolume();
  if (applyVolume_) applyVolume_(volume_);
  Play("volume");
}

void RoundHud::StoveBurned(bool burned) {
  burnHint_->setVisible(burned && !finished_);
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
        if (t.shown != OrderStatus::Active || t.node->getNumberOfRunningActions()) continue;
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
  for (unsigned i = 0; i < (solo_ ? 1u : 2u); ++i) {
    messageLeft_[i] = 0;
    message_[i]->setString(" ");
  }
  alerts_ = OrderAlerts{};
  lastReject_ = 0;
  rewardLeft_ = 0;
  reward_->setVisible(false);
  feedbackState_ = TicketFeedback{};
  starsToShow_.clear();
  starLeft_ = 0;
  starPopup_->setVisible(false);
  resultDelay_ = 0;
  resultStars_->stopAllActions();
  resultStars_->removeAllChildren();
  burnHint_->setVisible(false);
  SetVolume(0);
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
  return {order.id, card, seconds, fill, clock, warning, glow, OrderStatus::Active};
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

void RoundHud::ShowNotice(const std::string& title, const std::string& line,
                          const std::string& extra, bool success) {
  const bool threeLines = !extra.empty();
  shortNotice_->setVisible(!threeLines);
  longNotice_->setVisible(threeLines);
  rewardText_->setColor(success ? kMint : kGold);
  rewardText_->setPositionY(threeLines ? 24.f : 12.f);
  rewardLine_->setPositionY(threeLines ? -4.f : -14.f);
  Fit(rewardText_, title, 304);
  Fit(rewardLine_, line, 304);
  rewardExtra_->setVisible(threeLines);
  if (threeLines) Fit(rewardExtra_, extra, 304);
  reward_->stopAllActions();
  reward_->setScale(.8f);
  reward_->setVisible(true);
  reward_->runAction(EaseBackOut::create(ScaleTo::create(.18f, 1.f)));
  rewardLeft_ = threeLines ? 2.f : 1.8f;
}

void RoundHud::NextStar() {
  if (starsToShow_.empty()) return;
  const int star = starsToShow_.front();
  starsToShow_.pop_front();
  starLeft_ = 1.6f;
  const char* praise[] = {"", "开了个好头！", solo_ ? "上菜越来越快啦！" : "配合越来越默契啦！", solo_ ? "今天你是金牌大厨！" : "你们是黄金搭档！"};
  Fit(starTitle_, std::string("解锁") + starNames[star] + "！", 254);
  Fit(starNote_, praise[star], 254);
  starPopup_->stopAllActions();
  starPopup_->setScale(.8f);
  starPopup_->setVisible(true);
  starPopup_->runAction(EaseBackOut::create(ScaleTo::create(.18f, 1.f)));
  if (star == 1) Play("first_star");
}

void RoundHud::TickFeedback(float seconds) {
  if (paused_) return;
  if (finished_ && result_->isVisible()) {
    if (resultDelay_ > 0 && (resultDelay_ -= seconds) <= 0) {
      resultStars_->setVisible(true);
      resultStars_->setScale(.72f);
      resultStars_->runAction(EaseBackOut::create(ScaleTo::create(.22f, 1.f)));
      Play("star");
    }
    return;
  }
  // 等开张铃落下再报第一批订单，避免两个声音挤在一起。
  if (openingLeft_ > 0 && (openingLeft_ -= seconds) <= 0) Play("new");
  if (bonusDelay_ > 0 && (bonusDelay_ -= seconds) <= 0) Play("bonus");
  for (unsigned i = 0; i < (solo_ ? 1u : 2u); ++i) {
    if (messageLeft_[i] > 0 && (messageLeft_[i] -= seconds) <= 0)
      message_[i]->setString(" ");
  }
  if (rewardLeft_ > 0 && (rewardLeft_ -= seconds) <= 0) reward_->setVisible(false);
  if (starLeft_ > 0 && (starLeft_ -= seconds) <= 0) starPopup_->setVisible(false);
  if (rewardLeft_ <= 0 && starLeft_ <= 0) NextStar();
  if (finished_ && rewardLeft_ <= 0 && starLeft_ <= 0) ShowResult(false);
}

void RoundHud::Refresh(const HudSnapshot& hud) {
  if (finished_) return;
  if (!paused_ && hud.status == RoundStatus::Paused) StopCues();
  paused_ = hud.status == RoundStatus::Paused;
  timeLeft_ = hud.remainingSeconds;
  if (taught_) {
    if (const auto* cue = alerts_.Update(hud)) {
      if (openingLeft_ <= 0) Play(cue);
    }
  }
  pause_->setVisible(taught_ && paused_ && !book_->isVisible() && !guide_->isVisible());
  for (auto* button : {pauseButton_, bookButton_, guideButton_})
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
      "20 秒内连续出餐，第二单 +5", 316);
  const int stars = RoundStars(static_cast<int>(hud.score));
  const std::string progress = stars == 3 ? "  三星" : " / " + std::to_string(kStarScores[stars]);
  Fit(team_, (solo_ ? "得分  " : "团队  ") + std::to_string(hud.score) + progress, 284);
  Fit(bonus_, "累计连单奖 " + std::to_string(hud.bonusTotal) + " 分", 280);
  for (int i = 0; i < (solo_ ? 1 : 2); ++i)
    Fit(score_[i], std::to_string(hud.playerPoints[i]) + " 分", 105);
  feedbackState_.Update(hud);
  const auto& delivery = hud.lastDelivery;
  if (feedbackState_.served && delivery.status == DeliveryStatus::Served &&
      delivery.orderId > 0 && delivery.orderId <= hud.orders.size()) {
    // 一盘菜可能连跳两档，先报出餐，再逐个亮星。
    for (int i = RoundStars(static_cast<int>(lastScore_)) + 1; i <= stars; ++i)
      starsToShow_.push_back(i);
    const auto& recipe = hud.orders[delivery.orderId - 1].recipe;
    std::string extra;
    if (delivery.bonus > 0)
      extra = "上菜真利落！" + std::to_string(hud.streak) + " 连单，额外 +" +
              std::to_string(delivery.bonus) + " 分";
    ShowNotice("成功出单  +" + std::to_string(delivery.points) + " 分",
               ServingLine(feedbackState_.delivered, recipe.id), extra, true);
    for (int i = 0; i < 2; ++i)
      if (delivery.playerPoints[i])
        Pop(rail_, "+" + std::to_string(delivery.playerPoints[i]), i ? 917.f : 288.f, 60, green);
    Pop(rail_, "+" + std::to_string(hud.score-lastScore_), 604, 52, red);
    lastScore_ = hud.score;
  }
  if (hud.status == RoundStatus::Finished) {
    feedbackBox_->setVisible(false);
    combo_->setVisible(false);
    rail_->setVisible(false);
    // 归零就记成绩，压哨亮星时直接返回也不会漏存。
    Finish(hud);
    return;
  }
  if (feedbackState_.missed && !feedbackState_.served) {
    rewardLeft_ = 0;
    reward_->setVisible(false);
  }
  if (starLeft_ <= 0 && starsToShow_.empty()) {
    if (feedbackState_.severalMissed)
      ShowNotice("有几单超时啦", "咱们加快点速度吧！");
    else if (feedbackState_.backlog && rewardLeft_ <= 0)
      ShowNotice("订单多起来啦", "先做快到时的那一单吧！");
  }

  auto ticketFor = [&](OrderId id) {
    return std::find_if(tickets_.begin(), tickets_.end(),
        [id](const Ticket& t) { return t.id == id; });
  };
  unsigned visible = static_cast<unsigned>(feedbackState_.notices.size());
  for (const auto& order : hud.orders) {
    if (order.status == OrderStatus::Active) {
      ++visible;
      continue;
    }
    auto found = ticketFor(order.id);
    if (found == tickets_.end()) continue;
    if (!feedbackState_.Shows(order.id)) {
      found->node->removeFromParent();
      tickets_.erase(found);
    }
  }
  const auto& notices = feedbackState_.notices;
  feedbackBox_->setVisible(!notices.empty());
  combo_->setVisible(notices.empty());
  if (!notices.empty()) {
    const auto& order = hud.orders[notices.front().id - 1];
    const bool served = order.status == OrderStatus::Served;
    const auto name = notices.size() > 1 ? std::to_string(notices.size()) + " 份订单" : order.recipe.name;
    Fit(feedback_, name + (served ? "  已出餐" : "  已超时"), 304);
    feedback_->setColor(served ? green : red);
  }
  const float pitch = 936.f / std::max(3u, visible);
  const float width = std::max(224.f, pitch - 10);
  unsigned pos = 0;
  for (const auto& order : hud.orders) {
    auto found = ticketFor(order.id);
    if (order.status != OrderStatus::Active && !feedbackState_.Shows(order.id)) continue;
    const Vec2 dest(17 + pitch * pos++, 560);
    // 同一位置换单或重新加载时，不能把上一张卡的印章留下。
    if (found != tickets_.end() && (found->node->getContentSize().width != width ||
        (found->shown != OrderStatus::Active && found->shown != order.status))) {
      found->node->removeFromParent();
      *found = CreateTicket(order, width);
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
    if (order.status != OrderStatus::Active) {
      if (ticket.shown != order.status) MarkClosed(ticket, order.status == OrderStatus::Served);
      ticket.shown = order.status;
      continue;
    }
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

void RoundHud::ShowResult(bool skip) {
  if (!result_->isVisible()) {
    reward_->setVisible(false);
    starPopup_->setVisible(false);
    starsToShow_.clear();
    StopCues();
    Play("close");
    result_->setVisible(true);
  }
  if (skip) {
    resultDelay_ = 0;
    resultStars_->stopAllActions();
    resultStars_->setScale(1.f);
    resultStars_->setVisible(true);
  }
}

void RoundHud::Finish(const HudSnapshot& hud) {
  finished_ = true;
  burnHint_->setVisible(false);
  const int total = static_cast<int>(hud.score);
  int served = 0, expired = 0;
  for (const auto& order : hud.orders) {
    if (order.status == OrderStatus::Served) ++served;
    if (order.status == OrderStatus::Expired) ++expired;
  }
  const int stars = RoundStars(total);
  const char* notes[] = {
      "下次再来点亮第一颗星吧！",
      "今天顺利开张，客人吃得很开心！",
      "上菜又快又稳，店里好热闹，今天收成不错呀！",
      "好评满堂，座无虚席！今天真是盈利满满！"};
  Fit(resultTitle_, stars ? "收获" + std::string(starNames[stars]) + "！" : "今天打烊啦！", 172);
  Fit(resultNote_, notes[stars], 570);
  resultStars_->setPosition(480, 501);
  resultStars_->setScale(1.f);
  resultStars_->setVisible(stars == 0);
  for (int i = 0; i < 3; ++i)
    Text(resultStars_, i < stars ? "★" : "☆", 38, (i-1)*54.f, 0, i < stars ? orange : cocoa);
  // 打烊铃结束后整排一起亮，只响一次。
  resultDelay_ = stars ? 2.f : 0;
  // 试玩不写纪录，只有超过本模式的最佳成绩才亮出标记。
  bool showBadge = trial_;
  if (!trial_) {
    auto* prefs = UserDefault::getInstance();
    if (total > prefs->getIntegerForKey(bestKey_.c_str(), 0)) {
      prefs->setIntegerForKey(bestKey_.c_str(), total);
      prefs->flush();
      showBadge = true;
    }
  }
  record_->setVisible(showBadge);
  outcome_->setPositionX(showBadge ? 548.f : 480.f);
  Fit(outcome_, (solo_ ? "得分 " : "团队 ") + std::to_string(total) + " 分", 258);
  Fit(stats_[0], "交付 " + std::to_string(served) + " 单", 158);
  Fit(stats_[1], "超时 " + std::to_string(expired) + " 单", 158);
  Fit(stats_[2], "最高 " + std::to_string(hud.bestStreak) + " 连单", 158);
  Fit(breakdown_[0], (solo_ ? "菜品分 " : "P1：贡献 ") + std::to_string(hud.playerPoints[0]), 128);
  if (!solo_) Fit(breakdown_[1], "P2：贡献 " + std::to_string(hud.playerPoints[1]), 128);
  Fit(breakdown_[2], "连单奖 " + std::to_string(hud.bonusTotal) + " 分", 140);
  if (rewardLeft_ <= 0 && starLeft_ <= 0 && starsToShow_.empty()) ShowResult(false);
}
}  // namespace screen
}  // namespace kitchen
