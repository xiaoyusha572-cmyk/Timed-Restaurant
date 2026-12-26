#pragma once

namespace kitchen {

// 菜单和对局沿用同一份音量设置
int GameVolume();
// 调整配乐音量时也会保存当前档位
void SetBackgroundMusicVolume(int percent);
void PauseBackgroundMusic(bool paused);
void StopBackgroundMusic();

}
