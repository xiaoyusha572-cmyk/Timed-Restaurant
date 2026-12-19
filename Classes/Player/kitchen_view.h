#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_

#include "Player/player_motion.h"

namespace cocos2d {
class Node;
class Sprite;
}

namespace kitchen {
// Scene nodes belong to the board. These handles live only in scene callbacks.
struct ChefView {
  cocos2d::Node* body;
  cocos2d::Node* arrow;
  cocos2d::Sprite* pose;
  cocos2d::Sprite* shoes[2];
  bool first;
  cocos2d::Node* impact;
  cocos2d::Node* target;
  cocos2d::Node* shadow;
  cocos2d::Node* carry;
};

ChefView MakeChef(cocos2d::Node* board, bool first);
void UpdateChef(const ChefView& view, const KitchenMap& map,
                PlayerPosition position, Facing facing, float step);
// Borrowed nodes use board coordinates. Attach art at local (0, 0).
void SyncStationAnchors(cocos2d::Node* layer, const KitchenMap& map);
cocos2d::Node* StationAnchor(cocos2d::Node* layer, int id);
void DrawKitchenEdges(cocos2d::Node* board, const KitchenMap& map);
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
