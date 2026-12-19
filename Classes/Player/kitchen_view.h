#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_

#include "Player/player_motion.h"

namespace cocos2d {
class Node;
}

namespace kitchen {
// Scene nodes belong to the board. These handles live only in scene callbacks.
struct ChefView {
  cocos2d::Node* body;
  cocos2d::Node* arrow;
  cocos2d::Node* left_shoe;
  cocos2d::Node* right_shoe;
  cocos2d::Node* target;
  cocos2d::Node* face;
  cocos2d::Node* shadow;
};

ChefView MakeChef(cocos2d::Node* board, bool first);
void UpdateChef(const ChefView& view, const KitchenMap& map,
                PlayerPosition position, Facing facing, float step);
void DrawKitchenEdges(cocos2d::Node* board, const KitchenMap& map);
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_KITCHEN_VIEW_H_
