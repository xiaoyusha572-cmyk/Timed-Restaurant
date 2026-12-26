# 背景音乐

《春のキッチン》由 もっぴーさうんど 作曲，来源为 [OpenTracks（原 DOVA-SYNDROME）](https://opentracks.com/bgm/detail/2881)。本项目按 [游戏使用条款](https://opentracks.com/help/articles/game_trpg/) 将剪辑后的音轨用作游戏背景音乐。随游戏提供 [署名与使用说明](../Resources/music/NOTICE.txt)。

## 在本机准备

1. 到曲目页自行取得原曲 MP3，存放在游戏仓库外。脚本只读取本机音频。
2. 安装或使用已有的 Python 3 和 FFmpeg，确保 `ffmpeg` 可从终端运行。在仓库根目录执行下面这条命令。Windows 的 Python 命令通常是 `python`，macOS 可改用 `python3`。路径替换成实际下载的 MP3。

   ```text
   python tools/prepare_music.py "路径/春のキッチン.mp3"
   ```

   如果手上已有从同一原曲解码的 44.1 kHz、16 位 PCM 单声道或立体声 WAV，用该 WAV 替换输入路径即可，处理 WAV 无需安装 FFmpeg。
3. 脚本输出单声道 PCM16 44.1 kHz 的 `Resources/music/kitchen-loop.wav`。重新构建时由项目的资源复制步骤放入程序目录。已有试玩包也可按同样相对路径放入游戏的 `Resources` 目录。随完整游戏包保留 `Resources/music/NOTICE.txt`。

仓库只保存导入脚本和署名。普通 CI 构建不获取第三方音轨，无本地音轨时游戏仍可运行。验收带配乐的包时，检查选关、开始营业、暂停恢复和结算之间的连续播放，并确认脚步、加工、订单提示仍清楚。
