#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
namespace cocos2d {
class Scene;
}
namespace kitchen {
// Adds a scene-owned diagnostic overlay for both keyboard layouts.
void AttachInputProbe(cocos2d::Scene* scene, bool show_motion = false);
}  // namespace kitchen
#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
