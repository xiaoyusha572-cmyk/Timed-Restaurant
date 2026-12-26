#include "OrderFlow/level_scenes.h"

#include "Player/InputProbe.h"
#include "OrderFlow/round_hud.h"

namespace kitchen {
namespace screen {
using namespace cocos2d;

const Color3B kInk(27, 57, 52);
const Color3B kPaper(252, 247, 225);
const Color3B kGold(255, 197, 85);
const Color3B kMint(168, 222, 190);

namespace {

void Fill(DrawNode* draw, float x, float y, float w, float h,
          const Color3B& color) {
  draw->drawSolidRect({x, y}, {x + w, y + h}, Color4F(color));
}

}

// 选关页和编辑器共用这层背景
Scene* Background() {
  auto* scene = Scene::create();
  scene->addChild(LayerColor::create(Color4B(kInk)), -10);
  return scene;
}

// 把创建文字的步骤放在一起，各页面只需指定内容和位置
Label* Text(Node* parent, const std::string& value, float size, float x, float y,
            const Color3B& color, float anchor_x) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
  const char* font = "Microsoft YaHei";
#elif (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
  const char* font = "PingFang SC";
#else
  const char* font = "Arial";
#endif
  auto* label = Label::createWithSystemFont(value, font, size);
  label->setAnchorPoint({anchor_x, 0.5f});
  label->setPosition(x, y);
  label->setColor(color);
  parent->addChild(label, 1);
  return label;
}

void Panel(Node* parent, float x, float y, float width, float height,
           const Color3B& color) {
  auto* shape = DrawNode::create();
  const float r = std::min(12.f, std::min(width, height) * 0.25f);
  Fill(shape, x + r, y, width - 2*r, height, color);
  Fill(shape, x, y + r, width, height - 2*r, color);
  for (float a : {x + r, x + width - r})
    for (float b : {y + r, y + height - r})
      shape->drawSolidCircle({a, b}, r, 0, 12, Color4F(color));
  parent->addChild(shape);
}

// 按钮的文字和底图共用一个点击区域
MenuItem* Button(Node* parent, const std::string& title, float x, float y,
                 float width, const Color3B& fill,
                 const std::function<void()>& activate) {
  auto skin = [&](bool pressed) {
    auto* node = Node::create();
    node->setContentSize({width, 44});
    auto* face = Node::create();
    node->addChild(face);
    face->setPosition(width/2, 22);
    face->setScale(pressed ? 0.97f : 1.f);
    Panel(face, -width/2 - 1, -25, width + 2, 48, Color3B(102, 54, 40));
    Panel(face, -width/2, -24, width, 46, Color3B(195, 126, 77));
    Panel(face, -width/2, -22, width, 44, fill);
    auto* glaze = DrawNode::create();
    face->addChild(glaze);
    const float edge = width / 2 - 10;
    glaze->drawSegment({-edge, 19}, {edge, 19}, 1, Color4F(1, 1, 1, 0.6f));
    for (float x : {-edge, edge})
      glaze->drawDot({x, 0}, 1.7f, Color4F(0.48f, 0.24f, 0.13f, 0.5f));
    Text(face, title, 17, 0, 0, kInk);
    return node;
  };
  auto* item = MenuItemSprite::create(skin(false), skin(true),
                                      [activate](Ref*) { activate(); });
  auto* menu = Menu::createWithItem(item);
  menu->setPosition(x, y);
  parent->addChild(menu, 3);
  return item;
}

const char* LevelTitle(const ReviewLevel& level) {
  if (std::string(level.id) == "island") return "中央岛台";
  if (std::string(level.id) == "corridors") return "错位通道";
  return level.name;
}

}

// 正式关卡和编辑器试玩共用的游戏入口
cocos2d::Scene* CreateKitchenScene(const ReviewLevel& level, bool trial) {
  auto* scene = screen::Background();
  InitSession(scene, true, &level, trial);
  return scene;
}

// 选关时可以切换单人和双人模式
cocos2d::Scene* CreateLevelMenu(bool solo) {
  using namespace cocos2d;
  using namespace screen;
  auto* scene = Background();
  DrawMenuBg(scene);
  auto* title = Label::createWithSystemFont("Timed Restaurant", "Georgia", 39);
  title->setPosition(480, 630);
  title->setColor(Color3B(255, 226, 159));
  title->enableShadow(Color4B(83, 34, 20, 245), {1.5f, -2.f}, 1);
  scene->addChild(title, 1);
  Text(scene, "限时餐厅", 19, 480, 599, kPaper);
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
  Button(scene, "全屏 / 窗口", 881, 464, 116, kMint, []() {
    Director::getInstance()->getEventDispatcher()->dispatchCustomEvent(
        kToggleFullscreen);
  });
#endif

  // 把模式写进这次选用的关卡副本，保留原来的地图
  auto levels = Levels();
  for (auto& level : levels) level.solo = solo;
  auto switchMode = [solo]() {
    Director::getInstance()->replaceScene(CreateLevelMenu(!solo));
  };
  Button(scene, "单人模式", 392, 465, 160, solo ? kGold : kPaper,
         [solo, switchMode]() { if (!solo) switchMode(); });
  Button(scene, "双人模式", 568, 465, 160, solo ? kPaper : kGold,
         [solo, switchMode]() { if (solo) switchMode(); });
  // 鼠标和键盘可能同时触发开始，只切换一次场景
  auto entering = std::make_shared<bool>(false);
  auto open = [entering, levels](unsigned index, bool edit) {
    if (*entering) return;
    *entering = true;
    const auto& level = levels[index];
    Director::getInstance()->replaceScene(
        edit ? CreateLevelEditor(level) : CreateKitchenScene(level));
  };
  std::array<Node*, 2> cards{};
  std::array<Node*, 2> rings{};
  // 每张关卡卡片都按当前模式显示地图和最高分
  for (unsigned i = 0; i < levels.size(); ++i) {
    auto* card = Node::create();
    cards[i] = card;
    card->setPosition(36 + 456.f * i, 0);
    scene->addChild(card, 1);
    auto* ring = Node::create();
    rings[i] = ring;
    card->addChild(ring, -1);
    Panel(ring, -5, 77, 442, 335, kGold);
    Panel(card, -2, 79, 436, 330, Color3B(94, 49, 34));
    Panel(card, 0, 82, 432, 325, kPaper);
    Panel(card, 21, 163, 390, 198, i ? Color3B(64, 47, 76)
                                     : Color3B(178, 104, 61));
    Panel(card, 0, 400, 432, 7, i ? Color3B(89, 88, 126) : Color3B(223, 118, 94));
    const Color3B accent = i ? Color3B(63, 53, 99) : Color3B(143, 59, 35);
    Panel(card, 23, 365, 40, 27, accent);
    Text(card, i ? "02" : "01", 17, 43, 378, kPaper);
    Text(card, LevelTitle(levels[i]), 23, 74, 378, accent, 0);
    Text(card, i ? "灯笼夜市 · 进阶" : "暖阳午市 · 入门", 16, 342, 378, accent);
    DrawPreview(card, levels[i], {24, 166});
    DrawLevelRecord(card, levels[i], accent);
    Button(card, "开始游戏  " + std::to_string(i + 1), 137, 112, 226,
           kGold, [i, open]() { open(i, false); });
    Button(card, "编辑地图", 336, 112, 144, kMint, [i, open]() { open(i, true); });
  }
  // 鼠标和方向键共用同一个选中位置
  auto selected = std::make_shared<unsigned>(0);
  auto select = [cards, rings, selected](unsigned choice) {
    *selected = choice;
    for (unsigned i = 0; i < cards.size(); ++i) {
      cards[i]->stopAllActions();
      cards[i]->runAction(EaseSineOut::create(MoveTo::create(
          0.12f, Vec2(cards[i]->getPositionX(), choice == i ? 6.f : 0.f))));
      rings[i]->setVisible(choice == i);
    }
  };
  select(0);
  auto* hover = EventListenerMouse::create();
  hover->onMouseMove = [select, selected](EventMouse* mouse) {
    const auto point = mouse->getLocation();
    if (point.y < 82 || point.y > 413) return;
    for (unsigned i = 0; i < 2; ++i) {
      const float x = 36 + i * 456.f;
      if (*selected != i && point.x >= x && point.x < x + 432)
        select(i);
    }
  };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(hover, scene);
  Panel(scene, 148, 8, 664, 60, Color3B(75, 39, 32));
  Text(scene, "← → 选关       回车 开始       E 编辑       1 / 2 快速进入",
       15, 480, 53, kGold);
  Text(scene, solo ? "Tab 切换模式      P1   WASD + E" : "Tab 切换模式      P1   WASD + E        P2   方向键 + /",
       15, 480, 24, kPaper);
  auto* keys = EventListenerKeyboard::create();
  keys->onKeyReleased = [select, selected, open, switchMode](EventKeyboard::KeyCode key, Event*) {
    using Key = EventKeyboard::KeyCode;
    if (key == Key::KEY_TAB) { switchMode(); return; }
    if (key == Key::KEY_LEFT_ARROW) select(0);
    if (key == Key::KEY_RIGHT_ARROW) select(1);
    if (key == Key::KEY_ENTER) open(*selected, false);
    if (key == Key::KEY_E) open(*selected, true);
    if (key == Key::KEY_1) open(0, false);
    if (key == Key::KEY_2) open(1, false);
  };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, scene);
  return scene;
}

}
