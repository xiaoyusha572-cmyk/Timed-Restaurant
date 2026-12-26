#include "background_music.h"

#include "wav_effect.h"

#include <algorithm>

namespace kitchen {
namespace {

constexpr char kMusicFile[] = "music/kitchen-loop.wav";
constexpr char kVolumeKey[] = "kitchen.audio.volume";
constexpr int kDefaultVolume = 60;
constexpr int kMusicVolume = 24;

struct BackgroundTrack {
  WavEffect player;
  bool started = false;
};

BackgroundTrack& Track() {
  // 菜单与关卡共享一个播放器，切场景时可以沿用当前播放进度。
  static BackgroundTrack track;
  return track;
}

}  // namespace

int GameVolume() {
  const auto value = cocos2d::UserDefault::getInstance()->getIntegerForKey(
      kVolumeKey, kDefaultVolume);
  return std::max(0, std::min(100, value));
}

void SetBackgroundMusicVolume(int percent) {
  const auto master = std::max(0, std::min(100, percent));
  auto* preferences = cocos2d::UserDefault::getInstance();
  if (master != GameVolume()) {
    preferences->setIntegerForKey(kVolumeKey, master);
    preferences->flush();
  }
  auto& track = Track();
  // 总音量为零时保留播放进度，恢复声音时从原位置继续。
  if (!track.started && master && cocos2d::FileUtils::getInstance()->isFileExist(kMusicFile)) {
    track.started = track.player.Play(kMusicFile, kMusicVolume, true);
  }
  track.player.SetOutputVolume(master);
}

void PauseBackgroundMusic(bool paused) {
  auto& track = Track();
  if (paused) track.player.Pause();
  else track.player.Resume();
}

void StopBackgroundMusic() {
  auto& track = Track();
  track.player.Stop();
  track.started = false;
}

}  // namespace kitchen
