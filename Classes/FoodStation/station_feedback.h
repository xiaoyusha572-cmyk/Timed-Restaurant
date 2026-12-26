#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <string>
#include <unordered_map>

#include "FoodStation/food_station.h"
#include "wav_effect.h"

namespace cocos2d {
class DrawNode;
class Node;
class Sprite;
class Vec2;
}

namespace kitchen {
struct StationActionFeedback;

// 选关、地图编辑器和局内显示共用正式食材图集。
bool DrawSupplyArt(cocos2d::Node& parent, StationId id,
                   const cocos2d::Vec2& position, float size);
bool DrawDishArt(cocos2d::Node& parent, const Recipe& recipe,
                 const cocos2d::Vec2& position, float size);

// Each scene owns its sounds. Interface cues can still play while paused.
class KitchenAudio {
 public:
  enum class Scope { Gameplay, Interface };

  KitchenAudio() = default;
  ~KitchenAudio();
  KitchenAudio(const KitchenAudio&) = delete;
  KitchenAudio& operator=(const KitchenAudio&) = delete;
  void PlayOneShot(const std::string& resource, float volume = 1.0f,
                   Scope scope = Scope::Gameplay);
  void PlaySoundCheck();
  void SyncLoop(StationId channel, const char* resource);
  void SetRoundStatus(RoundStatus status);
  void StopAll();
  void SetVolume(float volume);
  void SetMuted(bool muted);
  bool IsMuted() const { return muted_; }

 private:
  // 让脚步、取放、切菜等短音可以同时响，炉锅的循环声单独保留。
  std::array<WavEffect, 4> one_shots_;
  std::size_t next_voice_ = 0;
  std::unordered_map<std::string, std::chrono::steady_clock::time_point> last_played_;
  std::unordered_map<StationId, WavEffect> loops_;
  RoundStatus status_ = RoundStatus::Ready;
  float volume_ = 0.62f;
  bool muted_ = false;
};

// Nodes belong to the current scene.
class StationFeedbackView {
 public:
  StationFeedbackView(cocos2d::Node* station_layer,
                      const std::array<cocos2d::Node*, 2>& carries,
                      const std::array<cocos2d::Node*, 2>& players);

  void Refresh(const FoodStations& food, const std::array<ItemId, 2>& hands);
  void Interact(unsigned player, const StationActionFeedback& event);
  void Advance(double effective_seconds, bool stove_moved, bool move_warning);
  void Reset();

  KitchenAudio& Audio() { return audio_; }

 private:
  struct StationArt {
    cocos2d::DrawNode* drawing = nullptr;
    cocos2d::DrawNode* effects = nullptr;
    cocos2d::Node* food = nullptr;
    cocos2d::Sprite* flame = nullptr;
    ItemId item = kNoFoodItem;
    std::size_t portions = 0;
    ProcessingStage stage = ProcessingStage::Idle;
    double progress = 0;
    bool burn_warning = false;
    bool animated = false;
    bool uses_food_art = false;
    double chop_until = 0;
    double plate_until = 0;
    double bin_until = 0;
  };

  cocos2d::Node* station_layer_;
  std::array<cocos2d::DrawNode*, 2> carry_icons_{};
  std::array<cocos2d::Node*, 2> carry_art_{};
  std::array<ItemId, 2> displayed_hands_{};
  std::array<cocos2d::DrawNode*, 2> reject_icons_{};
  std::array<double, 2> reject_until_{};
  std::array<double, 2> take_until_{};
  std::unordered_map<StationId, StationArt> stations_;
  KitchenAudio audio_;
  double time_ = 0;
  bool move_warning_ = false;
};
}  // namespace kitchen
