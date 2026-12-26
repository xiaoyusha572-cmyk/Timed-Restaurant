# Windows 构建及资源检查

[工作流](../.github/workflows/windows-build.yml) 在推送、PR 和手动触发时分别构建 Win32 Debug 与 Release。相同分支或 PR 的新运行会取消此前仍在进行的运行。构建、资源检查、制品上传和解压试玩分别记录。

## 工具与命令

使用 windows-2025-vs2026、Visual Studio 18 2026 的 C++ 工具链、Python 3.12、CMake 4.3.1。Cocos2d-x 4.0 和 metal-support-22 均由工作流固定提交。以下 PowerShell 在已包含本轮工具的游戏根目录执行，使用全新 SDK 目录。Mac 的补丁和编译选项不用于 Windows。

```powershell
$ErrorActionPreference = 'Stop'
python -m pip install cmake==4.3.1
git clone https://github.com/cocos2d/cocos2d-x.git .ci/cocos2d-x
git -C .ci/cocos2d-x checkout --detach e3438ed3fd10a304b7ca2cd3dad9b29fead818d2
python .github/scripts/prepare-cocos.py .ci/cocos2d-x
if ($LASTEXITCODE) { throw 'SDK setup failed' }
$sdk = (Resolve-Path .ci/cocos2d-x).Path
$py = (Get-Command python).Source
cmake -S . -B build-win32 -G 'Visual Studio 18 2026' -A Win32 '-DCMAKE_POLICY_VERSION_MINIMUM=3.5' '-DCMAKE_POLICY_DEFAULT_CMP0141=NEW' '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded' "-DPYTHON_COMMAND=$py" "-DCOCOS2DX_ROOT_PATH=$sdk"
if ($LASTEXITCODE) { throw 'Configure failed' }
foreach ($config in 'Debug','Release') {
  cmake --build build-win32 --config $config --target KitchenGame -- /m:1 /nr:false
  if ($LASTEXITCODE) { throw 'Build failed' }
  python .github/scripts/check-runtime.py "build-win32/bin/KitchenGame/$config"
  if ($LASTEXITCODE) { throw 'Resources failed' }
}
Start-Process .\build-win32\bin\KitchenGame\Release\KitchenGame.exe -WorkingDirectory (Resolve-Path build-win32/bin/KitchenGame/Release)
```

## 如何判断结果

- 检查器要求非空 EXE、至少一个非空 DLL，并逐字节比较关键资源和源文件。两图、角色、岛台、工位和许可为共用项。A 试做场景检查 OGG，带订单场景检查四张食材图集、关键 WAV 和仓库中其余 WAV。DLL 是否齐全仍需在另一台电脑解压运行验证。
- 带背景音乐模块的版本必须保留 music/NOTICE.txt。音轨不随 Git 分发。完整包需按联调版 docs/BGM.md 在本机导入后重新构建，再执行 `python .github/scripts/check-runtime.py build-win32/bin/KitchenGame/Release --require-music`。保留授权说明、项目及引擎许可、启动说明和提交号。
- 默认不上传游戏包或额外诊断压缩包，可在 Actions 查看各步骤日志。需要临时检查包时，在 Windows build 的 Run workflow 选择目标分支，勾选 upload_release。只上传 Release，名称含完整 SHA，保留 3 天。下载后核对 SHA，完整解压再启动。
- 上传失败时分别检查编译和资源步骤。新策略不删除任何已有制品，也不保证额度立即恢复。若代码通过但上传受限，按同一 SHA 在本地构建并复核。正式包由 C 统一交付。
