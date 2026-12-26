#ifndef TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
#define TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
namespace cocos2d {
class Scene;
}
namespace kitchen {
struct ReviewLevel;
// Adds the playable kitchen or the separate two-player keyboard diagnostic.
void AttachInputProbe(cocos2d::Scene* scene, bool show_motion = false,
                      const ReviewLevel* level = nullptr, bool trial = false);
}  // namespace kitchen
#endif  // TIMED_RESTAURANT_CLASSES_PLAYER_INPUTPROBE_H_
