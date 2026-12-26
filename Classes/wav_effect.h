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

// 每个播放器单独控制一段声音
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

  // 先让系统停止读取，再释放这段音频
  void Stop() {
    if (!output || !(header.dwFlags & WHDR_PREPARED)) return;
    if (header.dwFlags & WHDR_INQUEUE) waveOutReset(output);
    waveOutUnprepareHeader(output, &header, sizeof(header));
  }

  bool Play(const std::string& path, int volume, bool loop = false) {
    // 按单声道 WAV 的格式读取声音
    // 文件头或采样格式不符就跳过
    const auto data = cocos2d::FileUtils::getInstance()->getDataFromFile(path);
    const auto* bytes = data.getBytes();
    const auto length = data.getSize();
    const auto maxLength = 44100 * 2 * (loop ? 60 : 2) + 44;
    if (!bytes || length <= 44 || length > maxLength || length % 2 ||
        std::memcmp(bytes, "RIFF", 4) || std::memcmp(bytes + 8, "WAVEfmt ", 8) ||
        std::memcmp(bytes + 36, "data", 4)) return false;
    WAVEFORMATEX format{};
    std::memcpy(&format, bytes + 20, 16);
    if (format.wFormatTag != WAVE_FORMAT_PCM || format.nSamplesPerSec != 44100 ||
        format.nChannels != 1 || format.wBitsPerSample != 16 ||
        format.nBlockAlign != 2 || format.nAvgBytesPerSec != 88200) return false;
    if (!output && waveOutOpen(&output, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
      output = nullptr;
      cocos2d::log("WAV: audio device unavailable");
      return false;
    }
    Stop();
    // 系统播放时还要读这些采样，所以把它们留在播放器里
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
      return false;
    }
    return true;
  }

  void SetOutputVolume(int percent) {
    if (!output) return;
    // 左右声道使用同一个音量
    const auto channel = static_cast<DWORD>(0xffffu * percent / 100);
    waveOutSetVolume(output, channel | (channel << 16));
  }
#else
 private:
  // 其他平台通过引擎返回的编号控制这段声音
  int id = -1;
  float sourceVolume = 1.f;
 public:
  void Pause() { if (id >= 0) cocos2d::AudioEngine::pause(id); }
  void Resume() { if (id >= 0) cocos2d::AudioEngine::resume(id); }
  ~WavEffect() { Stop(); }
  void Stop() {
    if (id >= 0) cocos2d::AudioEngine::stop(id);
    id = -1;
  }
  bool Play(const std::string& path, int volume, bool loop = false) {
    Stop();
    sourceVolume = volume / 100.f;
    id = cocos2d::AudioEngine::play2d(path, loop, sourceVolume);
    return id >= 0;
  }
  void SetOutputVolume(int percent) {
    if (id >= 0) cocos2d::AudioEngine::setVolume(id, sourceVolume * percent / 100.f);
  }
#endif
};
}
