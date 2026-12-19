#include "Player/kitchen_view.h"

#include <cstdlib>

#include "OrderFlow/level_scenes.h"
#include "Player/chef_pose.h"
#include "cocos2d.h"

namespace kitchen {
namespace {
void AddPreview(cocos2d::Node* anchor, bool station) {
  if (!std::getenv("KITCHEN_ANCHOR_PREVIEW")) return;
  auto* dot = cocos2d::DrawNode::create();
  anchor->addChild(dot);
  const cocos2d::Vec2 point = station ? cocos2d::Vec2(0, 13) : cocos2d::Vec2::ZERO;
  dot->drawSolidCircle(point, station ? 2 : 4, 0, 20, {0.15f, 0.17f, 0.2f, 1});
  dot->drawSolidCircle(point, station ? 1.4f : 3, 0, 20, {1, 0.83f, 0.17f, 1});
}
}  // namespace

cocos2d::Node* StationAnchor(cocos2d::Node* layer, int id) {
  return layer && id > 0 ? layer->getChildByTag(id) : nullptr;
}

void SyncStationAnchors(cocos2d::Node* layer, const KitchenMap& map) {
  // The layer owns one persistent node per ID, including across redraws.
  for (auto* node : layer->getChildren()) node->setVisible(false);
  for (int y = 0; y < map.Height(); ++y) {
    for (int x = 0; x < map.Width(); ++x) {
      const int id = map.StationAt({x, y});
      if (!id) continue;
      auto* node = StationAnchor(layer, id);
      if (!node) {
        node = cocos2d::Node::create();
        layer->addChild(node, 0, id);
        AddPreview(node, true);
      }
      const auto center = StationCenter({x, y});
      node->setPosition(center.x, center.y);
      node->setVisible(true);
    }
  }
}

ChefView MakeChef(cocos2d::Node* board, bool first) {
  using cocos2d::Color4F;
  using cocos2d::DrawNode;
  using cocos2d::Vec2;
  const Color4F ink(0.09f, 0.16f, 0.19f, 1);
  const Color4F coat = first ? Color4F(0.81f, 0.21f, 0.09f, 1)
                             : Color4F(0.04f, 0.34f, 0.63f, 1);
  auto* body = DrawNode::create();
  board->addChild(body);
  const Color4F hair(0.29f, 0.15f, 0.12f, 1);
  const Color4F skin(1, 0.81f, 0.65f, 1);
  auto* shadow = DrawNode::create();
  shadow->drawSolidCircle({0, 0}, 9, 0, 24, Color4F(0.23f, 0.11f, 0.08f, 0.24f));
  shadow->setScaleY(0.32f);
  board->addChild(shadow, -1);
  body->drawSolidCircle({0, -2}, 7, 0, 24, ink);
  body->drawSolidCircle({0, -2}, 6.4f, 0, 24, coat);
  for (float side : {-1.f, 1.f}) {
    body->drawSolidCircle({side * 6, -2}, 2.5f, 0, 16, Color4F::WHITE);
    body->drawSolidCircle({side * 6, -3.5f}, 1.8f, 0, 16, skin);
  }
  body->drawSolidCircle({0, 4}, 7.2f, 0, 28, hair);
  auto* face = DrawNode::create();
  body->addChild(face);
  face->drawSolidCircle({0, 3.3f}, 5.6f, 0, 24, skin);
  for (float side : {-1.f, 1.f}) {
    face->drawSolidCircle({side * 2.2f, 3}, 0.85f, 0, 12, ink);
    face->drawSolidCircle({side * 3.5f, 1.6f}, 0.9f, 0, 12,
                          Color4F(1, 0.55f, 0.49f, 1));
  }
  face->drawSegment({-0.6f, 1}, {0.6f, 1}, 0.35f, hair);
  auto* hat = DrawNode::create();
  body->addChild(hat, 1);
  for (float r : {3.8f, 3.2f}) {
    for (float x : {-4.f, 0.f, 4.f})
      hat->drawSolidCircle({x, x == 0 ? 11.f : 9.5f}, r, 0, 20,
                           r > 3.5f ? hair : Color4F::WHITE);
  }
  hat->drawSolidRect({-5, 6}, {5, 10}, Color4F::WHITE);
  hat->drawSolidRect({-5, 6}, {5, 7}, coat);
  auto* pin = DrawNode::create();
  body->addChild(pin, 2);
  if (first) {
    pin->drawSolidCircle({0, -5}, 5, 0, 24, coat);
  } else {
    const Vec2 diamond[] = {{0, 1}, {7, -5}, {0, -11}, {-7, -5}};
    pin->drawSolidPoly(diamond, 4, coat);
  }
  auto* badge = screen::Text(pin, first ? "P1" : "P2", 23, 0, -5,
                             screen::kPaper);
  badge->setScale(0.25f);
  auto shoe = [body, ink](float x) {
    auto* foot = DrawNode::create();
    foot->drawSolidCircle({x, -7}, 2, 0, 12, ink);
    body->addChild(foot, -1);
    return foot;
  };
  auto* arrow = DrawNode::create();
  body->addChild(arrow);
  const Vec2 outline[] = {{10, 5}, {17, 0}, {10, -5}};
  const Vec2 fill[] = {{11, 3}, {15, 0}, {11, -3}};
  arrow->drawSolidPoly(outline, 3, ink);
  arrow->drawSolidPoly(fill, 3, coat);

  // Separate insets keep both outlines visible on a shared workstation.
  auto* target = DrawNode::create();
  board->addChild(target, -1);
  const float r = first ? 19 : 16;
  for (float sign : {-1.0f, 1.0f}) {
    const float edge = sign * (r - 1);
    target->drawSolidRect({-r, edge - 1}, {r, edge + 1}, coat);
    target->drawSolidRect({edge - 1, -r}, {edge + 1, r}, coat);
  }
  target->setVisible(false);
  auto* carry = cocos2d::Node::create();
  board->addChild(carry, 1);
  carry->setVisible(false);
  AddPreview(carry, false);
  return {body, arrow, shoe(-4), shoe(4), target, face, shadow, carry};
}

void UpdateChef(const ChefView& view, const KitchenMap& map,
                PlayerPosition position, Facing facing, float step) {
  const auto carry = CarryPosition(position, facing);
  view.carry->setPosition(carry.x, carry.y);
  view.body->setPosition(position.x, position.y);
  const Cell direction = FacingOffset(facing);
  view.face->setVisible(facing != Facing::Up);
  view.face->setPosition(direction.x * 1.5f, direction.y * 0.5f);
  view.shadow->setPosition(position.x, position.y - 9);
  const float angle = direction.x < 0 ? 180.0f : -90.0f * direction.y;
  view.left_shoe->setPositionY(step);
  view.right_shoe->setPositionY(-step);
  view.body->setRotation(3 * step);
  view.arrow->setRotation(angle - 3 * step);
  view.arrow->setPositionY(facing == Facing::Up ? 5 : 0);
  const Cell cell = HighlightCell(map, position, facing);
  view.target->setVisible(map.Contains(cell));
  view.target->setPosition((cell.x + 0.5f) * kTileSize,
                           (cell.y + 0.5f) * kTileSize);
}

// Gameplay-only detailing leaves the editor and menu previews unchanged.
void DrawKitchenEdges(cocos2d::Node* board, const KitchenMap& map) {
  using cocos2d::Color4F;
  auto* detail = cocos2d::DrawNode::create();
  board->addChild(detail, -2);
  const Color4F shade(0.07f, 0.17f, 0.18f, 0.26f);
  const Color4F light(1, 1, 1, 0.56f);
  for (int y = 0; y < map.Height(); ++y) {
    for (int x = 0; x < map.Width(); ++x) {
      const Cell cell{x, y};
      if (map.Walkable(cell)) continue;
      const float left = static_cast<float>(x * kTileSize);
      const float bottom = static_cast<float>(y * kTileSize);
      const float right = left + kTileSize;
      const float top = bottom + kTileSize;
      if (map.StationAt(cell)) {
        detail->drawSolidRect({left + 3, top - 5}, {right - 3, top - 3}, light);
        detail->drawSolidRect({left + 3, bottom + 3}, {right - 3, bottom + 6},
                              shade);
      } else {
        detail->drawSolidRect({left, bottom}, {right, bottom + 6}, shade);
        detail->drawSolidRect({left + 1, top - 3}, {right - 1, top - 1}, light);
        for (float pin : {left + 5, right - 5}) {
          detail->drawSolidCircle({pin, top - 7}, 1.3f, 0, 10, shade);
        }
      }
    }
  }
}
}  // namespace kitchen
