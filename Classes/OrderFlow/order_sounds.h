#pragma once

#include <array>
#include "wav_effect.h"

namespace kitchen {
namespace screen {

// 三条短音通道分别给订单、交付和奖励，连单时不打断出餐声。
class OrderSounds {
 public:
  enum Channel { Order, Service, Reward };

  void Play(const std::string& name, int volume, Channel channel) {
    if (volume <= 0) return;
    const auto path = "OrderCues/" + name + ".wav";
    auto* files = cocos2d::FileUtils::getInstance();
    if (!files->isFileExist(path)) return;
    voices_[channel].Play(path, volume);
  }

  void Stop() {
    for (auto& voice : voices_) voice.Stop();
  }

 private:
  std::array<WavEffect, 3> voices_;
};
}  // namespace screen
}  // namespace kitchen
