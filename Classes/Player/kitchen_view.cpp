#include "Player/kitchen_view.h"

#include <cstdlib>

#include "OrderFlow/level_scenes.h"
#include "Player/chef_pose.h"
#include "cocos2d.h"

namespace kitchen {
namespace {
// Scale art about the soles. The footprint, marker and hit tests stay in
// map units, independently of the resolution of the portrait sheet.
constexpr float kChefScale = 1.42f;
constexpr float kFootOffset = 9.f;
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

void SyncStationAnchors(cocos2d::Node* layer, const KitchenMap& map, bool night) {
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
        screen::AttachIdleSign(node, id, night);
        AddPreview(node, true);
      }
      const auto center = StationCenter({x, y});
      node->setPosition(center.x, center.y);
      node->setVisible(true);
    }
  }
}

ChefView::ChefView(cocos2d::Node* board, bool first) : first_(first) {
  using cocos2d::Color4F;
  using cocos2d::DrawNode;
  using cocos2d::Vec2;
  const Color4F ink(0.09f, 0.16f, 0.19f, 1);
  const Color4F coat = first ? Color4F(0.81f, 0.21f, 0.09f, 1)
                             : Color4F(0.04f, 0.34f, 0.63f, 1);
  auto* body = DrawNode::create();
  body_ = body;
  board->addChild(body);
  auto* shadow = DrawNode::create();
  shadow_ = shadow;
  board->addChild(shadow, -1);
  for (int radius = 5; radius <= 11; radius += 2) {
    shadow->drawSolidCircle({0, 0}, radius, 0, 24,
                            Color4F(0.15f, 0.06f, 0.09f, 0.11f));
  }
  shadow->setScaleY(0.42f);
  pose_ = cocos2d::Sprite::create("atelier/portraits.png");
  if (pose_) {
    body->addChild(pose_);
    pose_->setScale(40.f / (pose_->getTexture()->getContentSize().width / 3));
    pose_->setAnchorPoint({0.5f, 1.f});
    for (auto& shoe : shoes_) {
      shoe = cocos2d::Sprite::createWithTexture(pose_->getTexture());
      shoe->setScale(pose_->getScale());
      body->addChild(shoe, -1);
    }
  } else {
    body->drawSolidCircle({0, 0}, 8, 0, 20, coat);
  }
  auto* pin = DrawNode::create();
  body->addChild(pin, 2);
  pin->setPosition(-12, 19);
  pin->setScale(1.f / kChefScale);
  if (first) {
    pin->drawSolidCircle({0, 0}, 6.6f, 0, 24, Color4F::WHITE);
    pin->drawSolidCircle({0, 0}, 5.8f, 0, 24, coat);
  } else {
    const Vec2 rim[] = {{0, 7.5f}, {8.6f, 0}, {0, -7.5f}, {-8.6f, 0}};
    pin->drawSolidPoly(rim, 4, Color4F::WHITE);
    const Vec2 diamond[] = {{0,6}, {7,0}, {0,-6}, {-7,0}};
    pin->drawSolidPoly(diamond, 4, coat);
  }
  screen::Text(pin, first ? "P1" : "P2", 22, 0, 0, screen::kPaper)->setScale(0.28f);
  auto* impact = DrawNode::create();
  impact_ = impact;
  board->addChild(impact, 2);
  for (float dy : {-3.f, 0.f, 3.f})
    impact->drawSegment({16,dy}, {19,dy*1.6f}, 0.7f, Color4F(1,0.66f,0.12f,1));
  impact->setVisible(false);
  auto* arrow = DrawNode::create();
  arrow_ = arrow;
  arrow->setScale(.82f);
  body->addChild(arrow);
  const Vec2 outline[] = {{10, 5}, {17, 0}, {10, -5}};
  const Vec2 fill[] = {{11, 3}, {15, 0}, {11, -3}};
  const Vec2 rim[] = {{9, 6.5f}, {18.5f, 0}, {9, -6.5f}};
  arrow->drawSolidPoly(rim, 3, Color4F::WHITE);
  arrow->drawSolidPoly(outline, 3, ink);
  arrow->drawSolidPoly(fill, 3, coat);

  // Open corners keep the station title and progress bar legible.
  // P1 sits outside P2, even when both chefs target the same cell.
  auto* target = DrawNode::create();
  target_ = target;
  board->addChild(target, -1);
  const float r = first ? 18.5f : 15.5f;
  for (float x : {-1.f, 1.f}) {
    for (float y : {-1.f, 1.f}) {
      const Vec2 corner(x * r, y * r);
      const Vec2 side = corner - Vec2(x * 5, 0);
      const Vec2 end = corner - Vec2(0, y * 8);
      for (bool rim : {true, false}) {
        const float width = rim ? 1.48f : 1.f;
        const auto color = rim ? Color4F::WHITE : coat;
        target->drawSegment(side, corner, width, color);
        target->drawSegment(corner, end, width, color);
      }
    }
  }
  target->setVisible(false);
  carry_ = cocos2d::Node::create();
  board->addChild(carry_, 1);
  carry_->setScale(.82f);
  carry_->setVisible(false);
  AddPreview(carry_, false);
}

void ChefView::Reset(PlayerPosition position, Facing facing, Cell target) {
  motion_ = ChefMotion{};
  carry_->setVisible(false);
  Draw(position, facing, target);
}

void ChefView::Interact(bool accepted, bool carrying) {
  carry_->setVisible(carrying);
  if (accepted) motion_.Reach();
}

void ChefView::Advance(PlayerPosition before, PlayerPosition position,
                       Direction input, Facing facing, Cell target, float seconds) {
  motion_.Advance(before, position, input, seconds);
  Draw(position, facing, target);
}

void ChefView::Turn(Facing facing) {
  facing_ = facing;
  has_pose_ = true;
  const auto crop = PortraitFor(first_, facing);
  const float unit = pose_->getTexture()->getContentSize().width / 1536.f;
  pose_->setTextureRect({(crop.center - 150) * unit, crop.top * unit,
                         300 * unit, crop.seam * unit});
  pose_->setFlippedX(crop.mirror);
  for (int i = 0; i < 2; ++i) {
    const int x = crop.profile ? crop.center - 64 : crop.center + (i - 1) * 76;
    shoes_[i]->setTextureRect({x * unit, (crop.top + crop.seam - 18) * unit,
                               (crop.profile ? 128 : 76) * unit,
                               (529 - crop.seam) * unit});
    shoes_[i]->setFlippedX(crop.mirror);
  }
}

void ChefView::Draw(PlayerPosition position, Facing facing, Cell target) {
  const auto hand = CarryPosition(position, facing);
  const float scale = pose_ ? kChefScale : 1.f;
  const float origin = position.y + kFootOffset * (scale - 1.f);
  carry_->setPosition(position.x + (hand.x - position.x) * 1.18f,
                      origin + (pose_ ? 11.f : 0.f) + (hand.y - position.y) * .32f);
  body_->setPosition(position.x, origin);
  const Cell dir = FacingOffset(facing);
  const float step = motion_.step();
  const float lift = std::abs(step);
  const float reach = motion_.extension();
  if (pose_) {
    if (!has_pose_ || facing != facing_) Turn(facing);
    // Lean only the upper body toward an accepted target. Hands, shoes
    // and the logical collision footprint keep their own coordinates.
    const float sway = dir.x ? 0.f : 0.65f * step;
    pose_->setPosition(sway + dir.x * reach * 1.6f,
                       29 + lift + 0.5f * motion_.breath() + dir.y * reach * 1.2f);
    for (int i = 0; i < 2; ++i) {
      const float sign = i ? 1.f : -1.f;
      const float x = dir.x ? sign * step * 3.f : sign * 2.97f;
      // Only the travelling foot lifts. The supporting shoe stays grounded.
      const float swing = std::max(0.f, sign * step);
      shoes_[i]->setPosition(x, -8.f + 2.f * swing);
      shoes_[i]->setRotation(-dir.x * 9.f * swing);
    }
  }
  shadow_->setPosition(position.x, position.y - kFootOffset);
  shadow_->setScaleX(1.16f - 0.09f * lift);
  const float angle = dir.x < 0 ? 180.f : -90.f * dir.y;
  impact_->setVisible(motion_.touching());
  impact_->setPosition(position.x, position.y);
  impact_->setRotation(angle);
  const float squash = motion_.compression();
  body_->setScale(scale * (1 + 0.06f * squash), scale * (1 - 0.09f * squash));
  body_->setRotation(2 * step);
  arrow_->setRotation(angle - 2 * step);
  arrow_->setPositionY(facing == Facing::Up ? 18 : 0);
  target_->setVisible(target.x >= 0);
  if (target.x >= 0) {
    const auto center = StationCenter(target);
    target_->setPosition(center.x, center.y);
  }
}

// A single reusable batch below actors and live station icons. Use only
// effective round seconds so pause, restart and the editor stay deterministic.
void DrawWindowLight(cocos2d::DrawNode* light, bool night, float time) {
  using cocos2d::Color4F;
  using cocos2d::Vec2;
  light->clear();
  // DrawNode::clear removes geometry only. Keep the same two sprites
  // across frames, pause and restart. Missing art leaves the dust visible.
  if (time == 0 && light->getChildrenCount() == 0) {
    for (int i = 0; i < 2; ++i) {
      auto* glow = cocos2d::Sprite::create("atelier/kenney/circle_05.png");
      if (!glow) break;
      const float width = glow->getContentSize().width;
      glow->setColor(night ? cocos2d::Color3B(255, 145, 60)
                           : cocos2d::Color3B(255, 244, 179));
      glow->setBlendFunc(cocos2d::BlendFunc::ADDITIVE);
      glow->setScaleX((night ? 220.f : 330.f) / width);
      glow->setScaleY((night ? 210.f : 156.f) / width);
      glow->setRotation(night ? 0.f : 25.f);
      glow->setPosition(night ? Vec2(i ? 851 : 13, 419)
                               : Vec2(70 + 105 * i, 262 - 119 * i));
      light->addChild(glow);
    }
  }
  int offset = 0;
  for (auto* glow : light->getChildren()) {
    const float wave = std::sin(time * (night ? 1.6f : 0.75f) + offset);
    glow->setOpacity(static_cast<unsigned char>(night ? 88 + 14 * wave
                                                      : 28 + 5 * wave));
    offset += 2;
  }
  for (int i = 0; i < 16; ++i) {
    const float phase = std::fmod(time * (0.07f + 0.01f * (i % 4)) +
                                  i * 0.618f, 1.f);
    const float x = 8 + (i * 43 % 107) + 6 * std::sin(phase * 6.28f + i);
    const float y = 74 + (i * 53 % 204) + 72 * phase;
    const float alpha = 0.74f * std::sin(phase * 3.14159f);
    const Vec2 point(night && i % 2 ? 864 - x : x, y);
    light->drawDot(point, 2.7f, Color4F(1, 0.83f, 0.38f, alpha * 0.22f));
    light->drawDot(point, 1.1f, Color4F(1, 0.95f, 0.69f, alpha));
  }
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
