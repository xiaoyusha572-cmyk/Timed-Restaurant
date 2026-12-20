#pragma once

#include "cocos2d.h"
#include <cstring>
#include <vector>

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
#include <mmsystem.h>
#else
#include "audio/include/AudioEngine.h"
#endif

namespace kitchen {

// 订单和取放共用这个短音播放器，音量只作用在当前声音上。
class WavEffect {
 public:
  WavEffect() = default;
  WavEffect(const WavEffect&) = delete;
  WavEffect& operator=(const WavEffect&) = delete;

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
 private:
  HWAVEOUT output = nullptr;
  WAVEHDR header{};
  std::vector<short> samples;

 public:
  void Pause() { if (output) waveOutPause(output); }
  void Resume() { if (output) waveOutRestart(output); }

  ~WavEffect() {
    Stop();
    if (output) waveOutClose(output);
  }

  void Stop() {
    if (!output || !(header.dwFlags & WHDR_PREPARED)) return;
    if (header.dwFlags & WHDR_INQUEUE) waveOutReset(output);
    waveOutUnprepareHeader(output, &header, sizeof(header));
  }

  void Play(const std::string& path, int volume, bool loop = false) {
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
      cocos2d::log("WAV: audio device unavailable");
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
    if (loop) {
      header.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
      header.dwLoops = 0xffffffffu;
    }
    if (waveOutPrepareHeader(output, &header, sizeof(header)) != MMSYSERR_NOERROR ||
        waveOutWrite(output, &header, sizeof(header)) != MMSYSERR_NOERROR) {
      Stop();
      cocos2d::log("WAV playback failed: %s", path.c_str());
    }
  }
#else
 private:
  int id = -1;
 public:
  void Pause() { if (id >= 0) cocos2d::AudioEngine::pause(id); }
  void Resume() { if (id >= 0) cocos2d::AudioEngine::resume(id); }
  ~WavEffect() { Stop(); }
  void Stop() {
    if (id >= 0) cocos2d::AudioEngine::stop(id);
    id = -1;
  }
  void Play(const std::string& path, int volume, bool loop = false) {
    Stop();
    id = cocos2d::AudioEngine::play2d(path, loop, volume / 100.f);
  }
#endif
};
}  // namespace kitchen
