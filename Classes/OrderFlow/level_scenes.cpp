#include "OrderFlow/level_scenes.h"

#include "Player/InputProbe.h"

namespace kitchen {
namespace screen {
using namespace cocos2d;

const Color3B kInk(27, 57, 52);
const Color3B kPaper(252, 247, 225);
const Color3B kGold(255, 197, 85);
const Color3B kMint(168, 222, 190);

namespace {

const Color3B kWall(71, 94, 84);

void Fill(DrawNode* draw, float x, float y, float w, float h,
          const Color3B& color) {
  draw->drawSolidRect({x, y}, {x + w, y + h}, Color4F(color));
}

const char* TileTitle(char tile) {
  switch (tile) {
    case '1': return "排骨";
    case '2': return "茄子";
    case '3': return "贝贝南瓜";
    case '5': return "皮蛋";
    case 'C': return "黄瓜";
    case '4': return "蒸锅";
    case '6': return "砧板";
    case '7': return "烤炉";
    case '8': return "垃圾桶";
    case '9': return "装盘";
    case 'T': return "炉位";
    case 'S': return "出餐";
    case 'A': return "P1";
    case 'B': return "P2";
    default: return "";
  }
}
}  // namespace

const char* SupplyTitle(char marker) {
  return IsSupplyMarker(marker) ? TileTitle(marker) : "";
}

Scene* Background() {
  auto* scene = Scene::create();
  scene->addChild(LayerColor::create(Color4B(kInk)), -10);
  return scene;
}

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
  Fill(shape, x, y, width, height, color);
  parent->addChild(shape);
}

MenuItem* Button(Node* parent, const std::string& title, float x, float y,
                 float width, const Color3B& fill,
                 const std::function<void()>& activate) {
  auto* item = MenuItem::create([activate](Ref*) { activate(); });
  item->setContentSize({width, 44});
  Panel(item, 0, -3, width, 44, Color3B(110, 70, 58));
  Panel(item, 0, 0, width, 44, fill);
  Panel(item, 3, 41, width - 6, 2, kPaper);
  Text(item, title, 18, width / 2, 22, kInk);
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

// 地图缩略图和游戏共用同一份布局。文件从上往下写，场景坐标从下往上数。
void DrawLayout(Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons) {
  auto* draw = DrawNode::create();
  board->addChild(draw);
  const bool preview = tile < 40;
  for (int y = 0; y < kReviewHeight; ++y) {
    for (int x = 0; x < kReviewWidth; ++x) {
      const char symbol = layout[kReviewHeight - 1 - y][x];
      const float left = x * tile;
      const float bottom = y * tile;
      const Vec2 center(left + tile / 2, bottom + tile / 2);
      const Color3B seam = night ? Color3B(46, 47, 72) : Color3B(215, 169, 122);
      Fill(draw, left, bottom, tile, tile, seam);
      Fill(draw, left + 1, bottom + 1, tile - 2, tile - 2,
           night ? ((x + y) % 2 ? Color3B(87, 94, 119) : Color3B(81, 88, 111))
                 : ((x + y) % 2 ? Color3B(255, 235, 194) : Color3B(248, 222, 177)));
      if (symbol == '.') continue;
      if (symbol == 'T') {
        Text(board, preview ? "T" : "备用炉位", 13, center.x, center.y,
             night ? kPaper : kInk);
        continue;
      }
      if (symbol == '#') {
        Fill(draw, left, bottom, tile, tile, kWall);
        Fill(draw, left + 2, bottom + 4, tile - 4, tile - 6,
             night ? Color3B(90, 40, 57) : Color3B(151, 81, 47));
        const float u = tile / 32;
        const Color3B trim = night ? Color3B(243, 156, 75) : Color3B(227, 151, 83);
        Fill(draw, left + 2*u, bottom + 24*u, 28*u, 4*u, trim);
        if (!night) {
          Fill(draw, left, bottom + 21*u, tile, 11*u, Color3B(255, 219, 199));
          for (int k = 0; k < 4; ++k)
            Fill(draw, left + 8*k*u, bottom + 21*u, 4*u, 11*u, Color3B(247, 180, 163));
          Fill(draw, left, bottom + 24*u, tile, 3*u, Color3B(234, 144, 134));
        }
        Fill(draw, left + 3*u, bottom + 6*u, 26*u, u, trim);
        if (night) {
          const Vec2 cut[] = {center + Vec2(0, 6*u), center + Vec2(6*u, 0),
                              center - Vec2(0, 6*u), center - Vec2(6*u, 0)};
          draw->drawSolidPoly(cut, 4, Color4F(trim));
          draw->drawSolidCircle(center, 3*u, 12, 12, Color4F(kWall));
        } else {
          Fill(draw, left + 11*u, bottom + 17*u, 10*u, 2*u, kPaper);
        }
        continue;
      }
      const bool spawn = symbol == 'A' || symbol == 'B';
      if (spawn && !show_spawns) continue;
      if (spawn) {
        draw->drawSolidCircle(center, tile * 0.41f, 0, 24,
            Color4F(symbol == 'A' ? Color3B(253, 144, 102) : Color3B(108, 187, 214)));
      } else {
        const bool supply = IsSupplyMarker(symbol);
        const auto color = symbol == 'S' ? kGold :
                           supply ? kMint : Color3B(234, 171, 133);
        Fill(draw, left + 2, bottom + 2, tile - 4, tile - 4, kInk);
        Fill(draw, left + 3, bottom + 5, tile - 6, tile - 8, color);
      }
      // 预览显示工位编号，正式场景显示名称。
      const std::string name = preview && LayoutStationId(symbol)
          ? std::to_string(LayoutStationId(symbol)) : TileTitle(symbol);
      const bool reserve_icon = station_icons && !spawn && symbol != 'S';
      Text(board, name, preview ? 13 : (symbol == '3' ? 14 : 18),
           center.x, center.y + (reserve_icon ? -14 : 1), kInk);
    }
  }
}

}  // namespace screen

cocos2d::Scene* CreateKitchenScene(const ReviewLevel& level, bool trial) {
  auto* scene = screen::Background();
  AttachInputProbe(scene, true, &level, trial);
  return scene;
}

cocos2d::Scene* CreateLevelMenu() {
  using namespace cocos2d;
  using namespace screen;
  auto* scene = Background();
  scene->addChild(LayerColor::create(Color4B(81, 51, 49, 255)), -5);
  auto* awning = DrawNode::create();
  scene->addChild(awning);
  for (int i = 0; i < 24; ++i) {
    Color4F fabric(i % 2 ? Color3B(238, 143, 125) : kPaper);
    awning->drawSolidRect({40.f*i, 700}, {40.f*i+40, 720}, fabric);
    awning->drawSolidCircle({40.f*i+20, 700}, 20, 0, 24, fabric);
  }
  Text(scene, "限时餐厅", 43, 480, 634, kPaper);
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
  Button(scene, "全屏 / 窗口", 842, 642, 164, kMint, []() {
    Director::getInstance()->getEventDispatcher()->dispatchCustomEvent(
        kToggleFullscreen);
  });
#endif
  Text(scene, "选择今日开店地点", 18, 480, 583, kGold);
  const auto& levels = ReviewLevels();
  auto entering = std::make_shared<bool>(false);
  auto open = [entering](unsigned index, bool edit) {
    if (*entering) return;
    *entering = true;
    const auto& level = ReviewLevels()[index];
    Director::getInstance()->replaceScene(
        edit ? CreateLevelEditor(level) : CreateKitchenScene(level));
  };
  std::array<Node*, 2> cards{};
  std::array<Node*, 2> rings{};
  for (unsigned i = 0; i < levels.size(); ++i) {
    auto* card = Node::create();
    cards[i] = card;
    card->setPosition(36 + 456.f * i, 0);
    scene->addChild(card, 1);
    auto* ring = Node::create();
    rings[i] = ring;
    card->addChild(ring, -1);
    Panel(ring, -5, 150, 442, 394, kGold);
    Panel(card, 0, 155, 432, 384, kPaper);
    Panel(card, 0, 530, 432, 9, i ? Color3B(89, 88, 126) : Color3B(223, 118, 94));
    Text(card, LevelTitle(levels[i]), 26, 24, 501, kInk, 0);
    Text(card, i ? "灯笼夜市 · 进阶" : "暖阳午市 · 入门", 16, 342, 501, kInk);
    auto* preview = Node::create();
    preview->setPosition(24, 285);
    card->addChild(preview, 1);
    DrawLayout(preview, levels[i].layout, 32, true, i == 1);
    Text(card, "150 秒    /    目标 75 分    /    移动烤炉", 15, 216, 260, kInk);
    Button(card, "开始游戏  " + std::to_string(i + 1), 137, 205, 226,
           kGold, [i, open]() { open(i, false); });
    Button(card, "编辑地图", 336, 205, 144, kMint, [i, open]() { open(i, true); });
  }
  auto selected = std::make_shared<unsigned>(0);
  auto select = [cards, rings, selected](unsigned choice) {
    *selected = choice;
    for (unsigned i = 0; i < cards.size(); ++i) {
      cards[i]->setPositionY(choice == i ? 6 : 0);
      rings[i]->setVisible(choice == i);
    }
  };
  select(0);
  auto* hover = EventListenerMouse::create();
  hover->onMouseMove = [select, selected](EventMouse* mouse) {
    const auto point = mouse->getLocation();
    if (point.y < 155 || point.y > 545) return;
    for (unsigned i = 0; i < 2; ++i) {
      const float x = 36 + i * 456.f;
      if (*selected != i && point.x >= x && point.x < x + 432)
        select(i);
    }
  };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(hover, scene);
  Text(scene, "左右键选关    回车开始    E 编辑    /    五料联调版暂不验分",
       17, 480, 110, kGold);
  Text(scene, "P1   WASD + E        P2   方向键 + 右 Shift        Tab 切换为 IJKL + U",
       17, 480, 64, kPaper);
  auto* keys = EventListenerKeyboard::create();
  keys->onKeyReleased = [select, selected, open](EventKeyboard::KeyCode key, Event*) {
    using Key = EventKeyboard::KeyCode;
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

}  // namespace kitchen
