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
  auto* shadow = DrawNode::create();
  board->addChild(shadow, -1);
  shadow->drawSolidCircle({0, 0}, 9, 0, 24, Color4F(0.18f, 0.09f, 0.12f, 0.28f));
  shadow->setScaleY(0.42f);
  cocos2d::Sprite* shoes[2]{};
  auto* pose = cocos2d::Sprite::create("atelier/portraits.png");
  if (pose) {
    body->addChild(pose);
    pose->setScale(40.f / (pose->getTexture()->getContentSize().width / 3));
    pose->setAnchorPoint({0.5f, 1.f});
    for (auto& shoe : shoes) {
      shoe = cocos2d::Sprite::createWithTexture(pose->getTexture());
      shoe->setScale(pose->getScale());
      body->addChild(shoe, -1);
    }
  } else {
    body->drawSolidCircle({0, 0}, 8, 0, 20, coat);
  }
  auto* pin = DrawNode::create();
  body->addChild(pin, 2);
  pin->setPosition(-12, 20);
  if (first) {
    pin->drawSolidCircle({0,0}, 5, 0, 24, coat);
  } else {
    const Vec2 diamond[] = {{0,6}, {7,0}, {0,-6}, {-7,0}};
    pin->drawSolidPoly(diamond, 4, coat);
  }
  screen::Text(pin, first ? "P1" : "P2", 22, 0, 0, screen::kPaper)->setScale(0.25f);
  auto* impact = DrawNode::create();
  board->addChild(impact, 2);
  for (float dy : {-3.f, 0.f, 3.f})
    impact->drawSegment({16,dy}, {19,dy*1.6f}, 0.7f, Color4F(1,0.66f,0.12f,1));
  impact->setVisible(false);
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
  return {body, arrow, pose, {shoes[0], shoes[1]}, first, impact, target, shadow, carry};
}

void UpdateChef(const ChefView& view, const KitchenMap& map,
                PlayerPosition position, Facing facing, float step) {
  const auto carry = CarryPosition(position, facing);
  view.carry->setPosition(carry.x, carry.y);
  view.body->setPosition(position.x, position.y);
  const Cell direction = FacingOffset(facing);
  if (view.pose) {
    const auto size = view.pose->getTexture()->getContentSize();
    // Rows identify the cook. Columns are front, profile and back.
    const float unit = size.width / 1536.f;
    const int row = view.first ? 0 : 1;
    const int column = facing == Facing::Down ? 0 : facing == Facing::Up ? 2 : 1;
    const bool left = facing == Facing::Left;
    const int frame = ChefFrame(view.first, facing, step);
    const float seam = view.first ? 454.f : 456.f;
    const float top = row * 512.f;
    const float center = column == 0 ? 280.f : column == 1 ? 766.f : 1256.f;
    if (view.pose->getTag() != frame) {
      view.pose->setTextureRect({(center - 150) * unit, top * unit,
                                 300 * unit, seam * unit});
      view.pose->setFlippedX(left);
      view.pose->setTag(frame);
      for (int i = 0; i < 2; ++i) {
        auto* shoe = view.shoes[i];
        const float x = column == 1 ? center - 64 : center + (i - 1) * 76;
        shoe->setTextureRect({x * unit, (top + seam - 18) * unit,
                              (column == 1 ? 128 : 76) * unit, (529 - seam) * unit});
        shoe->setFlippedX(left);
      }
    }
    const float lift = std::abs(step);
    view.pose->setPosition(0, 29 + lift);
    for (int i = 0; i < 2; ++i) {
      const float sign = i ? 1.f : -1.f;
      const float x = column == 1 ? sign * step * 3.f : sign * 2.97f;
      view.shoes[i]->setPosition(x, -8.0f + lift + sign * step);
    }
  }
  view.shadow->setPosition(position.x, position.y - 9);
  const float angle = direction.x < 0 ? 180.0f : -90.0f * direction.y;
  view.impact->setPosition(position.x, position.y);
  view.impact->setRotation(angle);
  view.body->setRotation(2 * step);
  view.arrow->setRotation(angle - 2 * step);
  view.arrow->setPositionY(facing == Facing::Up ? 18 : 0);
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
  for (int y = 0; y < map.Height(); ++y) {
    for (int x = 0; x < map.Width(); ++x) {
      if (map.Walkable({x,y}) || !map.Walkable({x,y-1})) continue;
      const auto center = StationCenter({x,y});
      detail->drawSolidRect({center.x-17, center.y-22},
                            {center.x+18, center.y-20}, shade);
    }
  }
}
}  // namespace kitchen
