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
const Color3B kFloor(233, 223, 193);
const Color3B kWall(71, 94, 84);

void Fill(DrawNode* draw, float x, float y, float w, float h,
          const Color3B& color) {
  draw->drawSolidRect({x, y}, {x + w, y + h}, Color4F(color));
}

const char* TileTitle(char tile) {
  switch (tile) {
    case '1': return "肉";
    case '2': return "番茄";
    case '3': return "生菜";
    case '4': return "蒸锅";
    case '6': return "砧板";
    case '7': return "炉子";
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
  Panel(item, 0, 0, width, 44, fill);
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
                bool show_spawns) {
  auto* draw = DrawNode::create();
  board->addChild(draw);
  const bool preview = tile < 40;
  for (int y = 0; y < kReviewHeight; ++y) {
    for (int x = 0; x < kReviewWidth; ++x) {
      const char symbol = layout[kReviewHeight - 1 - y][x];
      const float left = x * tile;
      const float bottom = y * tile;
      const Vec2 center(left + tile / 2, bottom + tile / 2);
      Fill(draw, left, bottom, tile, tile, kFloor);
      Fill(draw, left + 1, bottom + 1, tile - 2, tile - 2,
           (x + y) % 2 ? kPaper : Color3B(245, 238, 213));
      if (symbol == '.') continue;
      if (symbol == '#') {
        Fill(draw, left, bottom, tile, tile, kWall);
        Fill(draw, left + 2, bottom + 4, tile - 4, tile - 6,
             Color3B(94, 119, 105));
        continue;
      }
      const bool spawn = symbol == 'A' || symbol == 'B';
      if (spawn && !show_spawns) continue;
      if (spawn) {
        draw->drawSolidCircle(center, tile * 0.41f, 0, 24,
            Color4F(symbol == 'A' ? Color3B(253, 144, 102) : Color3B(108, 187, 214)));
      } else {
        const bool supply = symbol >= '1' && symbol <= '3';
        const auto color = symbol == 'S' ? kGold :
                           supply ? kMint : Color3B(234, 171, 133);
        Fill(draw, left + 2, bottom + 2, tile - 4, tile - 4, kInk);
        Fill(draw, left + 3, bottom + 5, tile - 6, tile - 8, color);
      }
      // 预览显示工位编号，正式场景显示名称。
      const std::string name = preview && !spawn
          ? (symbol == 'S' ? "10" : std::string(1, symbol)) : TileTitle(symbol);
      Text(board, name, preview ? 13 : 18, center.x, center.y + 1, kInk);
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
  Text(scene, "限时餐厅", 44, 480, 642, kPaper);
  Text(scene, "选择厨房", 22, 480, 586, kMint);
  const auto& levels = ReviewLevels();
  auto start = [](unsigned index) {
    Director::getInstance()->replaceScene(CreateKitchenScene(ReviewLevels()[index]));
  };
  for (unsigned i = 0; i < levels.size(); ++i) {
    const float x = 36 + 456.0f * i;
    Panel(scene, x, 155, 432, 384, kPaper);
    Text(scene, LevelTitle(levels[i]), 28, x + 24, 498, kInk, 0);
    auto* preview = Node::create();
    preview->setPosition(x + 24, 270);
    scene->addChild(preview, 1);
    DrawLayout(preview, levels[i].layout, 32, true);
    Button(scene, "开始游戏  " + std::to_string(i + 1), x + 137, 211, 226,
           kGold, [i, start]() { start(i); });
    Button(scene, "编辑地图", x + 336, 211, 144, kMint, [i]() {
      Director::getInstance()->replaceScene(CreateLevelEditor(ReviewLevels()[i]));
    });
  }
  Text(scene, "P1   WASD 移动 · E 交互          P2   方向键移动 · 右 Shift 交互",
       18, 480, 96, kPaper);
  Text(scene, "每局 150 秒   /   总分 75 分          F11  切换全屏", 16, 480, 57, kMint);
  auto* keys = EventListenerKeyboard::create();
  keys->onKeyReleased = [start](EventKeyboard::KeyCode key, Event*) {
    if (key == EventKeyboard::KeyCode::KEY_1) start(0);
    if (key == EventKeyboard::KeyCode::KEY_2) start(1);
  };
  scene->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keys, scene);
  return scene;
}

}  // namespace kitchen
