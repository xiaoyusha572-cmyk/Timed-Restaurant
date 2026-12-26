#pragma once

#include <functional>
#include <memory>

#include "Map/layout_view.h"
#include "cocos2d.h"

namespace kitchen {
constexpr char kToggleFullscreen[] = "kitchen.toggleFullscreen";

// 从选关页可以进入正式对局，也可以打开地图编辑器
cocos2d::Scene* CreateLevelMenu(bool solo = false);
cocos2d::Scene* CreateKitchenScene(const ReviewLevel& level, bool trial = false);
cocos2d::Scene* CreateLevelEditor(const ReviewLevel& level);

namespace screen {
extern const cocos2d::Color3B kInk;
extern const cocos2d::Color3B kPaper;
extern const cocos2d::Color3B kGold;
extern const cocos2d::Color3B kMint;

// 各页面共用的绘制函数
cocos2d::Scene* Background();
cocos2d::Label* Text(cocos2d::Node* parent, const std::string& value, float size,
                     float x, float y, const cocos2d::Color3B& color,
                     float anchor_x = 0.5f);
void Panel(cocos2d::Node* parent, float x, float y, float width, float height,
           const cocos2d::Color3B& color);
cocos2d::MenuItem* Button(cocos2d::Node* parent, const std::string& title,
                         float x, float y, float width,
                         const cocos2d::Color3B& fill,
                         const std::function<void()>& activate);
const char* LevelTitle(const ReviewLevel& level);
}
}
