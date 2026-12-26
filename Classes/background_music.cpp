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
  // 菜单和关卡共用一个播放器，换场景时音乐不会从头开始
  static BackgroundTrack track;
  return track;
}

}

// 读取上次保存的音量，范围限制在 0 到 100
int GameVolume() {
  const auto value = cocos2d::UserDefault::getInstance()->getIntegerForKey(
      kVolumeKey, kDefaultVolume);
  return std::max(0, std::min(100, value));
}

void SetBackgroundMusicVolume(int percent) {
  const auto master = std::max(0, std::min(100, percent));
  auto* preferences = cocos2d::UserDefault::getInstance();
  // 音量有变化时才写入设置
  if (master != GameVolume()) {
    preferences->setIntegerForKey(kVolumeKey, master);
    preferences->flush();
  }
  auto& track = Track();
  // 第一次有声音时才开始播放
  // 之后静音只调音量，保留播放进度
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

}
