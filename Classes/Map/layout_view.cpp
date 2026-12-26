#include "Map/layout_view.h"

#include "FoodStation/station_feedback.h"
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

// Paint on the floor layer only. Edited walls determine the light sources
// and open passages, so neither decoration creates a second collision map.
void DrawFloorAccents(DrawNode* floor, const ReviewLayout& layout,
                      float tile, bool night) {
  const float h = tile * kReviewHeight;
  if (!night) {
    // The window casts three soft strips separated by narrow mullions.
    for (int i = 0; i < 3; ++i) {
      const float y = h - tile * (0.25f + i * 1.22f);
      for (int k = 0; k < 6; ++k) {
        const float length = tile * (2.1f + k * 0.52f);
        const float drop = length * 0.45f;
        const Vec2 beam[] = {{0, y}, {length, y - drop},
                             {length, y - drop - tile}, {0, y - tile}};
        floor->drawSolidPoly(beam, 4, {1, 0.94f, 0.69f, 0.023f});
      }
    }
    return;
  }
  for (int row = 0; row < kReviewHeight; ++row) {
    for (int x = 0; x < kReviewWidth; ++x) {
      const int y = kReviewHeight - 1 - row;
      const Vec2 c((x + 0.5f) * tile, (y + 0.5f) * tile);
      if (layout[row][x] == '#' && (x + y) % 3 == 0) {
        for (int k = 1; k <= 7; ++k) {
          floor->drawSolidCircle(c, tile * (0.45f + k * 0.12f), 0, 32,
                                 {1, 0.38f, 0.09f, 0.04f});
        }
      }
      if (row == 0 || row + 1 == kReviewHeight || x == 0 ||
          x + 1 == kReviewWidth || layout[row - 1][x] != '#' ||
          layout[row + 1][x] != '#') continue;
      const auto open = [](char v) {
        return v == '.' || v == 'A' || v == 'B';
      };
      if (!open(layout[row][x]) || !open(layout[row][x - 1]) ||
          !open(layout[row][x + 1])) continue;
      // Paired brass inlays mark a walkable gap, never a wall or station.
      for (float sign : {-1.f, 1.f}) {
        const float edge = tile * 0.4f * sign;
        const Color4F brass(1, 0.75f, 0.39f, 0.84f);
        floor->drawSegment(c + Vec2(-tile * 0.34f, edge),
                           c + Vec2(tile * 0.34f, edge), tile * 0.012f, brass);
        for (float offset : {0.14f, 0.28f}) {
          const Vec2 tip = c + Vec2(tile * sign * offset, 0);
          for (float dy : {-0.09f, 0.09f}) {
            floor->drawSegment(tip, tip + Vec2(-sign * 0.08f, dy) * tile,
                               tile * 0.018f, brass);
          }
        }
      }
    }
  }
}

void DrawStovePad(Node* board, Vec2 center, float tile, bool night, bool mini) {
  auto* pad = DrawNode::create();
  board->addChild(pad);
  pad->setPosition(center);
  pad->setScale(tile / 72.f);
  const Color4F brass = night ? Color4F(1, 0.82f, 0.5f, 0.92f)
                              : Color4F(0.53f, 0.25f, 0.09f, 0.85f);
  pad->drawSolidCircle(Vec2::ZERO, 27, 0, 48,
                       night ? Color4F(0.14f, 0.07f, 0.18f, 0.62f)
                             : Color4F(1, 0.92f, 0.75f, 0.75f));
  pad->drawCircle(Vec2::ZERO, 26, 0, 48, false, brass);
  if (!mini) {
    auto* glint = Art(pad, "atelier/kenney/star_07.png", {18, 18}, {22, 22});
    if (glint) glint->setColor(Color3B(255, 223, 144));
  }
  for (float x : {-1.f, 1.f}) {
    for (float y : {-1.f, 1.f}) {
      const Vec2 corner(27 * x, 27 * y);
      pad->drawSegment(corner, {27 * x, 15 * y}, 1, brass);
      pad->drawSegment(corner, {15 * x, 27 * y}, 1, brass);
      pad->drawDot({22 * x, 22 * y}, 1.7f, brass);
    }
  }
  Text(board, mini ? "移" : "炉位", mini ? 10 : 15, center.x, center.y,
       night ? kPaper : kInk);
}

// Model the worktop in local 40-point cells. Only the pictogram comes
// from the atlas; its label and bevel belong to the menu, not the room.
void DrawCounterTop(DrawNode* top, int id, bool night) {
  const bool food = SupplyName(id)[0] != 0;
  // Cover only the idle drawing, leaving the live feedback layer intact.
  auto* wood = Art(top, "atelier/prep_benches.png", {0, 6}, {36, 36},
                   2, 1, night);
  if (wood) {
    auto crop = wood->getTextureRect();
    crop.origin.x += crop.size.width * .09f;
    crop.origin.y += crop.size.height * .05f;
    crop.size.width *= .82f;
    crop.size.height *= .54f;
    wood->setTextureRect(crop);
  }
  top->drawSolidCircle({1,4}, 8, 0, 24, {.25f,.1f,.04f,.12f});
  auto* icon = Art(top, "atelier/signs.png", {0,6}, {40,40}, 11,1,
                   id == kSecondPlatingId ? 8 : id-1);
  if (!icon) return;
  auto r = icon->getTextureRect();
  const float w = r.size.width;
  r.origin.x += .12f*w;
  r.origin.y += .064f*w;
  r.size = Size(.76f*w,.48f*w);
  icon->setTextureRect(r);
  icon->setScale((food ? 25.f : 32.f)/w);
  // Multiply the pale backing into the worktop instead of painting a card.
  icon->setBlendFunc(BlendFunc{backend::BlendFactor::DST_COLOR, backend::BlendFactor::ONE_MINUS_SRC_ALPHA});
}

void DrawCounter(Node* board, Vec2 c, float tile, int id, bool night) {
  auto* base = DrawNode::create();
  board->addChild(base);
  base->setPosition(c);
  base->setScale(tile/40);
  Art(base, "atelier/prep_benches.png", {0,0}, {40,40}, 2,1, night, -1);
  if (id == 10) DrawCounterTop(base, id, night);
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

DrawNode* MakeStoveWarning(Node* board, bool blocked) {
  auto* mark = DrawNode::create();
  board->addChild(mark, -1);
  mark->setVisible(false);
  const Color4F accent = blocked ? Color4F(0.9f, 0.17f, 0.08f, 1)
                                 : Color4F(1, 0.59f, 0.04f, 1);
  for (float sign : {-1.f, 1.f}) {
    for (float t = -18; t < 18; t += 9) {
      const float edge = sign * 18;
      const float end = t + (blocked ? 9 : 5);
      mark->drawSegment({edge, t}, {edge, end}, 1.2f, accent);
      mark->drawSegment({t, edge}, {end, edge}, 1.2f, accent);
    }
    for (float side : {-1.f, 1.f}) {
      const Vec2 tip(0, sign * (blocked ? 13 : 10));
      mark->drawSegment(tip, tip + Vec2(side * 4, sign * (blocked ? -3 : 3)),
                        1.1f, accent);
    }
  }
  return mark;
}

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
  auto rows = level.layout;
  if (level.solo) {
    for (auto& row : rows) for (auto& tile : row) if (tile == 'B') tile = '.';
  }
  DrawLayout(preview, rows, 32, true,
             std::string(level.id) == "corridors");
}

// 地图缩略图和游戏共用同一份布局。文件从上往下写，场景坐标从下往上数。
void DrawLayout(Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons) {
  const bool mini = tile < 40;
  const float w = tile * kReviewWidth, h = tile * kReviewHeight;
  const auto center = Vec2(w/2, h/2);
  if (!station_icons) {
    auto* floor = Art(board, night ? "atelier/dusk.png" : "atelier/noon.png",
                      center, {w,h});
    if (!floor) Panel(board, 0, 0, w, h, night ? kInk : kPaper);
    auto* accents = DrawNode::create();
    board->addChild(accents);
    DrawFloorAccents(accents, layout, tile, night);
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
        for (int layer = 0; layer < 4; ++layer) {
          const float d = tile * (0.41f + layer * 0.017f);
          const float depth = tile * (0.45f + layer * 0.017f);
          contact->drawSolidRect(c - Vec2(d, depth), c + Vec2(d, 0),
                                 {0.13f, 0.05f, 0.06f, 0.105f});
        }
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
        if (symbol == 'T') DrawStovePad(board, c, tile, night, mini);
        continue;
      }
      if (station_icons) {
        DrawCounter(board, c, tile, id, night);
        Text(board, TileTitle(symbol), id == 3 ? 9 : 11, c.x,
             c.y - tile * .277f, kInk);
        continue;
      }
      const float side = tile * 0.95f;
      if (IsSupplyMarker(symbol) &&
          DrawSupplyArt(*board, id, c + Vec2(0, side * .14f), side * .66f)) {
        Text(board, mini ? std::to_string(id) : TileTitle(symbol),
             mini ? 10 : (id == 3 ? 13 : 15), c.x, c.y - side * .27f, kInk);
        continue;
      }
      const bool drawn = Art(board, "atelier/signs.png", c, {side, side},
                             11, 1, id == kSecondPlatingId ? 8 : id - 1) != nullptr;
      Text(board, mini ? std::to_string(id) : TileTitle(symbol),
           mini ? 10 : (id == 3 ? 13 : 15), c.x,
           c.y - (drawn ? side * 0.23f : 0.f), kInk);
    }
  }
}

void AttachIdleSign(Node* anchor, int id, bool night) {
  // Keep the animated bin lid. The serving bell has its own static drawing.
  if (id == 8 || id == 10) return;
  auto* top = DrawNode::create();
  anchor->addChild(top, 1);
  top->setName("idle-sign");
  DrawCounterTop(top, id, night);
}

void KitchenBackdrop(Node* scene, bool night, bool editor) {
  const auto wood = night ? Color3B(41, 32, 58) : Color3B(85, 45, 41);
  const auto rim = night ? Color3B(187, 89, 55) : Color3B(202, 124, 83);
  scene->addChild(LayerColor::create(Color4B(wood)), -8);
  auto* frame = Node::create();
  scene->addChild(frame, -6);
  const char* trim = night ? "atelier/dusk_trim.png" : "atelier/noon_trim.png";
  if (editor) {
    Panel(frame, 40, 131, 880, 446, rim);
    for (int i = 0; i < 2; ++i)
      Art(frame, trim, {i ? 936.f : 24.f, 354}, {48, 432}, 3, 1, i, 1);
    Panel(frame, 40, 644, 880, 52, night ? Color3B(73, 51, 82)
                                        : Color3B(126, 62, 53));
    Panel(frame, 40, 86, 880, 36, night ? Color3B(61, 46, 76)
                                       : Color3B(112, 57, 42));
    return;
  }

  // Fit the cabinetry and the playable floor independently at their shared
  // toe kick. This leaves the continuous corners intact under the order rail.
  const float floorHeight = kReviewHeight * kPlayTile;
  const float wallHeight = 552 - kPlayBottom - floorHeight;
  const float split = night ? .292f : .258f;
  const float start = night ? .079f : .046f;
  const auto band = [frame, night](float from, float to, float y, float height) {
    auto* room = Art(frame, "atelier/kitchen_rooms.png", {480, y+height/2},
                     {960,height}, 1,2,night);
    if (!room) return;
    auto r = room->getTextureRect();
    r.origin.y += from * r.size.height;
    r.size.height *= to - from;
    room->setTextureRect(r);
    room->setScaleY(height / r.size.height);
  };
  band(split, .999f, kPlayBottom, floorHeight);
  band(start, split, kPlayBottom + floorHeight, wallHeight);
}

}  // namespace screen
}  // namespace kitchen
