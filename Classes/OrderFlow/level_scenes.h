#ifndef TIMED_RESTAURANT_CLASSES_ORDER_FLOW_LEVEL_SCENES_H_
#define TIMED_RESTAURANT_CLASSES_ORDER_FLOW_LEVEL_SCENES_H_

#include <functional>
#include <memory>

#include "Map/review_levels.h"
#include "cocos2d.h"

namespace kitchen {
constexpr char kToggleFullscreen[] = "kitchen.toggleFullscreen";

cocos2d::Scene* CreateLevelMenu();
cocos2d::Scene* CreateKitchenScene(const ReviewLevel& level, bool trial = false);
cocos2d::Scene* CreateLevelEditor(const ReviewLevel& level);

namespace screen {
extern const cocos2d::Color3B kInk;
extern const cocos2d::Color3B kPaper;
extern const cocos2d::Color3B kGold;
extern const cocos2d::Color3B kMint;

cocos2d::Scene* Background();
void KitchenBackdrop(cocos2d::Node* scene, bool night, bool editor);
const char* SupplyTitle(char marker);
cocos2d::Label* Text(cocos2d::Node* parent, const std::string& value, float size,
                     float x, float y, const cocos2d::Color3B& color,
                     float anchor_x = 0.5f);
void Panel(cocos2d::Node* parent, float x, float y, float width, float height,
           const cocos2d::Color3B& color);
cocos2d::MenuItem* Button(cocos2d::Node* parent, const std::string& title,
                         float x, float y, float width,
                         const cocos2d::Color3B& fill,
                         const std::function<void()>& activate);
void DrawLayout(cocos2d::Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons = false);
const char* LevelTitle(const ReviewLevel& level);
}  // namespace screen
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_ORDER_FLOW_LEVEL_SCENES_H_
