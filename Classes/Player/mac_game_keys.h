#pragma once

#include <functional>

#include "cocos2d.h"

namespace kitchen {
// 退出前等最后几帧画完
void WaitForFrames();
// 切换全屏和窗口模式
void ToggleFullscreen();
// 在游戏窗口接收按键
void InstallGameKeys(
    cocos2d::Scene* scene,
    std::function<void(cocos2d::EventKeyboard::KeyCode, bool)> handle,
    std::function<void()> clear);
}
