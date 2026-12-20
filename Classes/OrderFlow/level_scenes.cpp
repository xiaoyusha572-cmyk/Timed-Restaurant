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

// Atlas rectangles and destination dimensions are in design points.
Sprite* Art(Node* parent, const char* file, Vec2 center, Size size,
            int columns = 1, int rows = 1, int index = 0, int z = 0) {
  auto* texture = Director::getInstance()->getTextureCache()->addImage(file);
  if (!texture) return nullptr;
  const auto extent = texture->getContentSize();
  float w = extent.width / columns, h = extent.height / rows;
  auto* sprite = Sprite::createWithTexture(texture,
      Rect((index % columns) * w, (index / columns) * h, w, h));
  sprite->setPosition(center);
  sprite->setScale(size.width / w, size.height / h);
  parent->addChild(sprite, z);
  return sprite;
}

void Fill(DrawNode* draw, float x, float y, float w, float h,
          const Color3B& color) {
  draw->drawSolidRect({x, y}, {x + w, y + h}, Color4F(color));
}

const char* TileTitle(char tile) {
  switch (tile) {
    case '4': return "蒸锅";
    case '6': return "砧板";
    case '7': return "烤炉";
    case '8': return "垃圾桶";
    case '9': return "装盘 A";
    case 'P': return "装盘 B";
    case 'T': return "炉位";
    case 'S': return "出餐";
    case 'A': return "P1";
    case 'B': return "P2";
    default: return SupplyName(LayoutStationId(tile));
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
  const float r = std::min(12.f, std::min(width, height) * 0.25f);
  Fill(shape, x + r, y, width - 2*r, height, color);
  Fill(shape, x, y + r, width, height - 2*r, color);
  for (float a : {x + r, x + width - r})
    for (float b : {y + r, y + height - r})
      shape->drawSolidCircle({a, b}, r, 0, 12, Color4F(color));
  parent->addChild(shape);
}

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

// 地图缩略图和游戏共用同一份布局。文件从上往下写，场景坐标从下往上数。
void DrawLayout(Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons) {
  const bool mini = tile < 40;
  const float w = tile * kReviewWidth, h = tile * kReviewHeight;
  const auto center = Vec2(w/2, h/2);
  auto* floor = night ? Art(board, "atelier/dusk.png", center, {w,h})
                      : Art(board, "atelier/noon.png", center, {w,h});
  if (!floor) Panel(board, 0, 0, w, h, night ? kInk : kPaper);
  // Keep the light and cabinet contact shadows below all selectable objects.
  if (!night) {
    auto* shade = DrawNode::create();
    board->addChild(shade);
    for (int k = 1; k <= 8; ++k) {
      const float depth = k * tile * 0.035f;
      shade->drawSolidRect({0, h - depth}, {w, h}, {0.38f,0.16f,0.08f,0.027f});
    }
  }
  // If the footprint is edited, render only the remaining solid tiles.
  const bool island = !night && layout[2].compare(4, 4, "####") == 0 &&
                      layout[3].compare(4, 4, "####") == 0;
  if (island) {
    auto* shade = DrawNode::create();
    board->addChild(shade);
    for (int k = 1; k <= 8; ++k) {
      const float d = tile * k * 0.025f;
      shade->drawSolidRect({4*tile + d*0.35f, 2*tile - d},
                           {8*tile + d*0.75f, 4*tile - d},
                           {0.36f,0.15f,0.08f,0.05f});
    }
    if (!Art(board, "atelier/island.png", center, {4*tile, 2*tile}))
      Panel(board, 4*tile, 2*tile, 4*tile, 2*tile, Color3B(183, 102, 74));
  }
  // Draw contact shadows underneath the grid, never over the adjoining signs.
  auto* contact = DrawNode::create();
  board->addChild(contact);
  auto* grid = DrawNode::create();
  board->addChild(grid);
  for (int y = 0; y < kReviewHeight; ++y) {
    for (int x = 0; x < kReviewWidth; ++x) {
      const char symbol = layout[kReviewHeight - 1 - y][x];
      const Vec2 c((x + 0.5f)*tile, (y + 0.5f)*tile);
      if (show_spawns && !mini)
        grid->drawRect({x*tile,y*tile}, {(x+1)*tile,(y+1)*tile},
                       night ? Color4F(1, 0.88f, 0.64f, 0.46f)
                             : Color4F(0.38f, 0.19f, 0.12f, 0.38f));
      if (symbol == '.') continue;
      if (LayoutStationId(symbol) || (symbol == '#' && night)) {
        const float d = tile * 0.46f;
        contact->drawSolidRect(c - Vec2(d, tile * 0.53f), c + Vec2(d, 0),
                               Color4F(0.13f, 0.05f, 0.06f, 0.29f));
      }
      if (symbol == '#') {
        if (island && x >= 4 && x < 8 && y >= 2 && y < 4) continue;
        // Each cut-paper motif occupies exactly one wall cell, even after edits.
        if (night) {
          constexpr int kMotifRows[] = {1, 4, 6};
          if ((x + y) % 3 == 0) {
            if (Art(board, "atelier/lantern.png", c, {tile, tile})) continue;
          } else if (Art(board, "atelier/dusk_trim.png", c, {tile, tile}, 3, 9,
                         3 * kMotifRows[y % 3] + 2)) {
            continue;
          }
        }
        const int variant = (x + y) % 5 == 1;
        Art(board, "atelier/walls_detail.png", c, {tile,tile}, 4, 1,
            2*night + variant);
        continue;
      }
      if (symbol == 'A' || symbol == 'B') {
        if (show_spawns) {
          const float side = tile * 0.96f;
          Art(board, "atelier/portraits.png", c, {side, side}, 3, 2,
              symbol == 'A' ? 0 : 3);
          const float r = tile * 0.15f;
          const Vec2 pin(c.x - tile*0.28f, c.y + tile*0.26f);
          auto* badge = DrawNode::create();
          board->addChild(badge);
          if (symbol == 'A') {
            badge->drawSolidCircle(pin, r, 0, 20, Color4F(0.78f,0.18f,0.11f,1));
          } else {
            const Vec2 points[] = {pin + Vec2(0,r), pin + Vec2(1.3f*r,0),
                                   pin - Vec2(0,r), pin - Vec2(1.3f*r,0)};
            badge->drawSolidPoly(points, 4, Color4F(0.05f,0.28f,0.6f,1));
          }
          Text(board, TileTitle(symbol), mini ? 7 : 12, pin.x, pin.y, kPaper);
        }
        continue;
      }
      const int id = LayoutStationId(symbol);
      if (!id) {
        if (symbol == 'T')
          Text(board, mini ? "移" : "备用炉位", mini ? 12 : 14, c.x, c.y,
               night ? kPaper : kInk);
        continue;
      }
      // Live stations own their icons. Keep A's signs in menus and at the
      // serving point, which has no FoodStations renderer.
      if (station_icons && symbol != 'S') {
        const bool supply = IsSupplyMarker(symbol);
        if (!Art(board, "atelier/counters.png", c, {tile,tile},
                          2, 1, supply ? 0 : 1)) {
          Panel(board, x*tile+3, y*tile+3, tile-6, tile-6, Color3B(142, 83, 60));
          Panel(board, x*tile+5, y*tile+6, tile-10, tile-11,
                supply ? Color3B(210,226,173) : Color3B(255,219,164));
        }
        Text(board, TileTitle(symbol), id == 3 ? 12 : 14, c.x, c.y-tile*0.335f, kInk);
        continue;
      }
      const float side = tile * 0.95f;
      const bool drawn = Art(board, "atelier/signs.png", c, {side, side},
                             11, 1, id == kSecondPlatingId ? 8 : id - 1) != nullptr;
      Text(board, mini ? std::to_string(id) : TileTitle(symbol),
           mini ? 10 : (id == 3 ? 13 : 15), c.x,
           c.y - (drawn ? side * 0.23f : 0.f), kInk);
    }
  }
}

void KitchenBackdrop(Node* scene, bool night, bool editor) {
  const auto wood = night ? Color3B(41, 32, 58) : Color3B(85, 45, 41);
  const auto rim = night ? Color3B(187, 89, 55) : Color3B(202, 124, 83);
  scene->addChild(LayerColor::create(Color4B(wood)), -8);
  auto* frame = Node::create();
  scene->addChild(frame, -6);
  const float y = editor ? 138 : 120;
  Panel(frame, 40, y - 7, 880, 446, rim);
  const char* trim = night ? "atelier/dusk_trim.png" : "atelier/noon_trim.png";
  for (int i = 0; i < 2; ++i)
    Art(frame, trim, {i ? 936.f : 24.f, y + 216}, {48, 432}, 3, 1, i, 1);
  if (editor) {
    Panel(frame, 40, 644, 880, 52, night ? Color3B(73, 51, 82)
                                        : Color3B(126, 62, 53));
    Panel(frame, 40, 86, 880, 36, night ? Color3B(61, 46, 76)
                                       : Color3B(112, 57, 42));
  } else {
    Art(frame, "atelier/walls.png", {480, 612}, {960, 120}, 1, 2, night);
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
  Art(scene, "atelier/shop.png", {480,360}, {960,720}, 1, 1, 0, -5);
  Text(scene, "限 时 餐 厅", 39, 481, 618, Color3B(87, 35, 19));
  Text(scene, "限 时 餐 厅", 39, 480, 621, kPaper);
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
  Button(scene, "全屏 / 窗口", 881, 464, 116, kMint, []() {
    Director::getInstance()->getEventDispatcher()->dispatchCustomEvent(
        kToggleFullscreen);
  });
#endif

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
    auto* preview = Node::create();
    preview->setPosition(24, 166);
    card->addChild(preview, 1);
    DrawLayout(preview, levels[i].layout, 32, true, i == 1);
    Text(card, "150 秒   ·   目标 75 分   ·   双装盘台   ·   移动烤炉",
         14, 216, 148, accent);
    Button(card, "开始游戏  " + std::to_string(i + 1), 137, 112, 226,
           kGold, [i, open]() { open(i, false); });
    Button(card, "编辑地图", 336, 112, 144, kMint, [i, open]() { open(i, true); });
  }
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
  Text(scene, "P1   WASD + E        P2   方向键 + /",
       15, 480, 24, kPaper);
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
