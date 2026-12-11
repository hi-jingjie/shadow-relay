# 影子接力 · Shadow Relay

一个用 C++17 和 raylib 写的五关回合制解谜游戏。先留下行动轨迹，再让影子沿着你的路线走，同时操控现在的自己前往出口。

![第二关玩法演示：录下路线，影子踩住踏板开门，玩家走到出口](media/shadow-relay-level-2.gif)

[下载 v0.6.0 Windows 64 位试玩包（ZIP）](https://raw.githubusercontent.com/hi-jingjie/shadow-relay/main/playtest/ShadowRelay-v0.6.0-windows-x64.zip)，解压后双击 `ShadowRelay.exe`。试玩无需安装 VS Code 或编译器。

第一关先按两次 `D`，然后按 `Tab` 回到起点。绕过墙壁走到绿色出口，按 `Enter` 进入下一关。后续关卡要利用影子的路线来开门。

| 按键 | 操作 |
| --- | --- |
| 方向键或 WASD | 走一格 |
| 空格 | 等待一回合 |
| Tab | 完成当前轮录制，进入下一轮 |
| Z | 撤销当前录制或回放的一回合 |
| T | 保留录制，重试回放 |
| H | 开关影子下一步提示 |
| K | 逐条查看解谜提示，再按一次收起 |
| R | 重开本关 |
| Enter | 通关后继续 |
| F1 | 展开或收起完整操作说明 |
| 1–5 | 选择已解锁的关卡，也可以点击顶部关卡按钮 |
| V | 打开关卡编辑器 |

每次移动、撞墙和等待都算一个回合。每轮最多录制 16 回合。回放时影子先走，玩家再走。影子走完轨迹后留在最后一格，可以继续踩住踏板。第五关要录两条路线，第三轮两个影子一起重放；B 门只有在 A 和 B 两块踏板同时被踩住时才会开。

按 `Z` 撤销当前轮的一回合。回放中按 `T` 回到起点，保留已录好的路线；按 `R` 重开本关并清除录制。到达出口后，只要还没按 `Enter`，也能撤销或重试。`H` 控制下一格标记，`K` 提供两条由浅入深的解谜提示。

第四关的 C 门在踏板变空的那一回合和接下来的一回合还能穿过。到达出口会显示录制步数和回放步数，两项相加得出总步数。每关有步数挑战，部分关卡还要求当次回放不按 `T` 重试。最佳步数和解锁进度保存在本机的 `%LOCALAPPDATA%/ShadowRelay/progress.txt`。

棋盘上方显示当前阶段，录下第一步后可以点击 `Tab` 按钮继续。踏板生效和门开启时，棋盘上的对应格子会亮起，C 门有余时会直接在门格显示。通关后可以在成绩面板点击重试或下一关。

在编辑器里选择地块，左键放置，右键擦除。地图要有一个起点、一个出口，并为每种门配上同字母的踏板。点击「试玩」或按 `Enter` 可以试关，按 `Esc` 回到编辑状态。「保存」会把当前草稿写入本机的 `%LOCALAPPDATA%/ShadowRelay/custom-level.txt`，重启游戏后仍能载入。试玩自制地图不会改变战役成绩或解锁进度。

地图布局通过检查后，点击「复制地图码」或按 `Ctrl+C`，就能把这段文字发给朋友。对方用 v0.5.0 或更新版本打开编辑器，复制这段文字，再点击「粘贴地图码」或按 `Ctrl+V`。导入后可直接试玩，也可以手动保存到草稿。

编辑器中按 `Ctrl+Z` 撤销，按 `Ctrl+Y` 重做。一次拖画、一次重置或一次粘贴算一个编辑操作。

五张地图和规则在 [`src/game.cpp`](src/game.cpp)，界面在 [`src/main.cpp`](src/main.cpp)，提示和挑战在 [`src/guides.hpp`](src/guides.hpp)。成绩和编辑器存档分别由 [`src/progress.cpp`](src/progress.cpp) 和 [`src/editor.cpp`](src/editor.cpp) 管理。

## 从源码构建

准备 CMake 3.24 或更新版本和支持 C++17 的编译器，在项目文件夹运行以下命令。第一次配置时 CMake 会下载 raylib 5.5。

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

如果用 Visual Studio 生成器，游戏位于 `build/Release/ShadowRelay.exe`。单配置生成器（例如 Ninja）将游戏放在 `build/ShadowRelay.exe`。

这台电脑的便携工具链已放在 `%LOCALAPPDATA%/ShadowRelayBuild`。要在本机重新构建，可在项目文件夹的 PowerShell 里运行下面的命令。PATH 的修改仅在当前窗口有效。

```powershell
$relayTools = Join-Path $env:LOCALAPPDATA 'ShadowRelayBuild'
$env:Path = "$relayTools\gcc\w64devkit\bin;$relayTools\cmake\cmake-3.31.8-windows-x86_64\bin;$relayTools\ninja;$env:Path"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```
