#include "Map/layout_view.h"

#include "OrderFlow/level_scenes.h"

namespace kitchen {
namespace screen {
using namespace cocos2d;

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

void DrawMenuBackdrop(Node* scene) {
  Art(scene, "atelier/shop.png", {480,360}, {960,720}, 1, 1, 0, -5);
}

void DrawLevelPreview(Node* card, const ReviewLevel& level, const Vec2& origin) {
  auto* preview = Node::create();
  preview->setPosition(origin);
  card->addChild(preview, 1);
  DrawLayout(preview, level.layout, 32, true,
             std::string(level.id) == "corridors");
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
}  // namespace kitchen
