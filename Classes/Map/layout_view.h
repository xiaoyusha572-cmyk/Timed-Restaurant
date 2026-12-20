#ifndef TIMED_RESTAURANT_CLASSES_MAP_LAYOUT_VIEW_H_
#define TIMED_RESTAURANT_CLASSES_MAP_LAYOUT_VIEW_H_

#include "Map/review_levels.h"
#include "cocos2d.h"

namespace kitchen {
namespace screen {

cocos2d::DrawNode* MakeStoveWarning(cocos2d::Node* board, bool blocked);
void DrawMenuBackdrop(cocos2d::Node* scene);
void DrawLevelPreview(cocos2d::Node* card, const ReviewLevel& level,
                      const cocos2d::Vec2& origin);
void KitchenBackdrop(cocos2d::Node* scene, bool night, bool editor);
const char* SupplyTitle(char marker);
void DrawLayout(cocos2d::Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons = false);

}  // namespace screen
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_MAP_LAYOUT_VIEW_H_
