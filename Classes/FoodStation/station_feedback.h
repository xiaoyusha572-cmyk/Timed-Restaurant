#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <string>
#include <unordered_map>

#include "FoodStation/food_station.h"

namespace cocos2d {
class DrawNode;
class Node;
class Sprite;
}

namespace kitchen {
struct StationActionFeedback;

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
  struct Voice {
    int id = -1;
    std::chrono::steady_clock::time_point last_played{};
    float volume = 1;
  };
  std::unordered_map<std::string, Voice> voices_;
  std::unordered_map<StationId, int> loops_;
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
  void SetEffects(bool enabled) { effects_ = enabled; }
  bool HasEffects() const { return effects_; }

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
  bool effects_ = true;
  bool move_warning_ = false;
};
}  // namespace kitchen
