#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_

#include "Player/chef_pose.h"

namespace cocos2d {
class Node;
class DrawNode;
class Sprite;
}

namespace kitchen {
// The board owns the nodes. Only the hand and body anchors are shared
// with station feedback. Scene callbacks keep one view per player.
class ChefView {
 public:
  ChefView(cocos2d::Node* board, bool first);
  ChefView(const ChefView&) = delete;
  ChefView& operator=(const ChefView&) = delete;

  cocos2d::Node* body() const { return body_; }
  cocos2d::Node* carry() const { return carry_; }
  void Reset(PlayerPosition position, Facing facing, Cell target);
  void Interact(bool accepted, bool carrying);
  void Advance(PlayerPosition before, PlayerPosition position, Direction input,
               Facing facing, Cell target, float seconds);

 private:
  void Turn(Facing facing);
  void Draw(PlayerPosition position, Facing facing, Cell target);

  const bool first_;
  ChefMotion motion_;
  cocos2d::Node* body_;
  cocos2d::Node* arrow_;
  cocos2d::Sprite* pose_;
  cocos2d::Sprite* shoes_[2]{};
  cocos2d::Node* impact_;
  cocos2d::Node* target_;
  cocos2d::Node* shadow_;
  cocos2d::Node* carry_;
  Facing facing_ = Facing::Down;
  bool has_pose_ = false;
};

// Borrowed nodes use board coordinates. Attach art at local (0, 0).
void SyncStationAnchors(cocos2d::Node* layer, const KitchenMap& map, bool night);
cocos2d::Node* StationAnchor(cocos2d::Node* layer, int id);
void DrawWindowLight(cocos2d::DrawNode* light, bool night, float time);
void DrawKitchenEdges(cocos2d::Node* board, const KitchenMap& map);
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
