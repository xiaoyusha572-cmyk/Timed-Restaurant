#pragma once

#include "cocos2d.h"
#include <array>
#include <cstring>
#include <vector>

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
#include <mmsystem.h>
#else
#include "audio/include/AudioEngine.h"
#endif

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
  struct Voice {
    Voice() = default;
    Voice(const Voice&) = delete;
    Voice& operator=(const Voice&) = delete;

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
    HWAVEOUT output = nullptr;
    WAVEHDR header{};
    std::vector<short> samples;

    ~Voice() {
      Stop();
      if (output) waveOutClose(output);
    }

    void Stop() {
      if (!output || !(header.dwFlags & WHDR_PREPARED)) return;
      if (header.dwFlags & WHDR_INQUEUE) waveOutReset(output);
      waveOutUnprepareHeader(output, &header, sizeof(header));
    }

    void Play(const std::string& path, int volume) {
      // 本包的 WAV 统一使用 44 字节标准头、单声道 16 位 PCM。
      const auto data = cocos2d::FileUtils::getInstance()->getDataFromFile(path);
      const auto* bytes = data.getBytes();
      const auto length = data.getSize();
      if (!bytes || length <= 44 || length > 44100 * 4 + 44 || length % 2 ||
          std::memcmp(bytes, "RIFF", 4) || std::memcmp(bytes + 8, "WAVEfmt ", 8) ||
          std::memcmp(bytes + 36, "data", 4)) return;
      WAVEFORMATEX format{};
      std::memcpy(&format, bytes + 20, 16);
      if (format.wFormatTag != WAVE_FORMAT_PCM || format.nSamplesPerSec != 44100 ||
          format.nChannels != 1 || format.wBitsPerSample != 16 ||
          format.nBlockAlign != 2 || format.nAvgBytesPerSec != 88200) return;
      if (!output && waveOutOpen(&output, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        output = nullptr;
        cocos2d::log("Order cue: audio device unavailable");
        return;
      }
      Stop();
      // 系统异步读这段数据，只调当前声音的大小。
      samples.resize((length - 44) / 2);
      std::memcpy(samples.data(), bytes + 44, length - 44);
      for (auto& sample : samples) sample = static_cast<short>(sample * volume / 100);
      header = WAVEHDR{};
      header.lpData = reinterpret_cast<LPSTR>(samples.data());
      header.dwBufferLength = static_cast<DWORD>(length - 44);
      if (waveOutPrepareHeader(output, &header, sizeof(header)) != MMSYSERR_NOERROR ||
          waveOutWrite(output, &header, sizeof(header)) != MMSYSERR_NOERROR) {
        Stop();
        cocos2d::log("Order cue failed: %s", path.c_str());
      }
    }
#else
    int id = -1;
    ~Voice() { Stop(); }
    void Stop() {
      if (id >= 0) cocos2d::AudioEngine::stop(id);
      id = -1;
    }
    void Play(const std::string& path, int volume) {
      Stop();
      id = cocos2d::AudioEngine::play2d(path, false, volume / 100.f);
    }
#endif
  };
  std::array<Voice, 3> voices_;
};
}  // namespace screen
}  // namespace kitchen
