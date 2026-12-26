#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_MAC_GAME_KEYS_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_MAC_GAME_KEYS_H_

#include <functional>

#include "cocos2d.h"

namespace kitchen {
void FinishKitchenFrames();
void ToggleKitchenFullscreen();
void InstallGameKeys(
    cocos2d::Scene* scene,
    std::function<void(cocos2d::EventKeyboard::KeyCode, bool)> handle,
    std::function<void()> clear);
}  // namespace kitchen

#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_MAC_GAME_KEYS_H_
