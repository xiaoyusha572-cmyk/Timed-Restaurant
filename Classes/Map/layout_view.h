#pragma once

#include "Map/review_levels.h"
#include "cocos2d.h"

namespace kitchen {
namespace screen {

// 地图上的移炉提示
cocos2d::DrawNode* MakeStoveHint(cocos2d::Node* board, bool blocked);
void DrawMenuBg(cocos2d::Node* scene);
void DrawPreview(cocos2d::Node* card, const ReviewLevel& level,
                 const cocos2d::Vec2& origin);
// 给订单栏下方的墙面留出位置，不改变碰撞坐标
constexpr float kPlayTile = 60.f;
constexpr float kPlayLeft = (960.f - kReviewWidth * kPlayTile) / 2;
constexpr float kPlayBottom = 120.f;
void AddIdleSign(cocos2d::Node* anchor, int id, bool night);
void DrawKitchenBg(cocos2d::Node* scene, bool night, bool editor);
const char* SupplyText(char marker);
// 选关预览和地图编辑器共用的绘制入口
void DrawLayout(cocos2d::Node* board, const ReviewLayout& layout, float tile,
                bool show_spawns, bool night, bool station_icons = false);

}
}
