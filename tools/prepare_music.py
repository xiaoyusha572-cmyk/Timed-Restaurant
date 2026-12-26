"""将本地取得的《春のキッチン》制作成游戏使用的循环片段。"""

import argparse
import math
from pathlib import Path
import subprocess
import sys
import wave
from array import array


SAMPLE_RATE = 44100
# 两个相同乐句的对应位置及 80 毫秒交叠区间，单位都是采样帧。
LOOP_START = 1_087_682
LOOP_END = 3_261_178
CROSSFADE = 3_528


def read_pcm(source):
    if source.suffix.lower() == ".wav":
        with wave.open(str(source), "rb") as track:
            channels = track.getnchannels()
            if channels not in (1, 2) or track.getsampwidth() != 2 or track.getframerate() != SAMPLE_RATE:
                raise ValueError("WAV 必须是 44.1 kHz、16 位 PCM、单声道或立体声")
            data = track.readframes(track.getnframes())
        return data, channels

    if source.suffix.lower() != ".mp3":
        raise ValueError("请提供本地 MP3 或 PCM WAV")
    process = subprocess.run(
        ["ffmpeg", "-nostdin", "-v", "error", "-i", str(source), "-map", "0:a:0",
         "-ar", str(SAMPLE_RATE), "-ac", "2", "-f", "s16le", "pipe:1"],
        check=True, stdout=subprocess.PIPE,
    )
    return process.stdout, 2


def make_loop(data, channels):
    pcm = array("h")
    pcm.frombytes(data)
    if sys.byteorder != "little":
        pcm.byteswap()
    if len(pcm) // channels < LOOP_END + CROSSFADE:
        raise ValueError("音频太短，请使用曲目页对应的完整原曲")

    def mono(frame):
        sample = frame * channels
        if channels == 1:
            return pcm[sample]
        return (pcm[sample] + pcm[sample + 1]) * 0.5

    loop = array("h", (round(mono(frame)) for frame in range(LOOP_START + CROSSFADE, LOOP_END)))
    for index in range(CROSSFADE):
        blend = (1 - math.cos(math.pi * index / (CROSSFADE - 1))) * 0.5
        tail = mono(LOOP_END + index)
        head = mono(LOOP_START + index)
        loop.append(round(tail * (1 - blend) + head * blend))
    if sys.byteorder != "little":
        loop.byteswap()
    return loop


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="从曲目页取得的本地音频")
    args = parser.parse_args()

    try:
        pcm, channels = read_pcm(args.source.resolve(strict=True))
        loop = make_loop(pcm, channels)
        output = Path(__file__).resolve().parents[1] / "Resources" / "music" / "kitchen-loop.wav"
        output.parent.mkdir(parents=True, exist_ok=True)
        with wave.open(str(output), "wb") as track:
            track.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
            track.writeframes(loop.tobytes())
    except (OSError, ValueError, wave.Error, subprocess.CalledProcessError) as error:
        parser.exit(1, f"配乐处理失败：{error}\n")

    print(f"已准备 {len(loop) / SAMPLE_RATE:.2f} 秒配乐：{output}")


if __name__ == "__main__":
    main()
