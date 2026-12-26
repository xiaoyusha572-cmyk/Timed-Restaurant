#pragma once

namespace cocos2d {
class Scene;
}
namespace kitchen {
struct ReviewLevel;
// 启动一局游戏，或单独测试两人的按键
void InitSession(cocos2d::Scene* scene, bool show_motion = false,
                 const ReviewLevel* level = nullptr, bool trial = false);
}
