# 影子接力 · Shadow Relay

一个用 C++17 和 raylib 写的三关回合制解谜游戏。第一轮留下行动轨迹，第二轮让影子沿着你的轨迹走，同时操控现在的自己前往出口。

![第二关玩法演示：录下路线，影子踩住踏板开门，玩家走到出口](media/shadow-relay-level-2.gif)

[下载 v0.2.0 Windows 64 位试玩包（ZIP）](https://raw.githubusercontent.com/hi-jingjie/shadow-relay/main/playtest/ShadowRelay-v0.2.0-windows-x64.zip)，解压后双击 `ShadowRelay.exe`。试玩无需安装 VS Code 或编译器。

第一关先按两次 `D`，然后按 `Tab` 回到起点。绕过墙壁走到绿色出口，按 `Enter` 进入下一关。后两关要让影子踩住踏板，在门打开时穿过去。

| 按键 | 操作 |
| --- | --- |
| 方向键或 WASD | 走一格 |
| 空格 | 等待一回合 |
| Tab | 结束录制并开始重放 |
| Z | 回放时撤销一步 |
| R | 重开本关 |
| Enter | 通关后继续 |

每次移动、撞墙和等待都算一个回合。录制最多 16 回合。重放时，每回合影子先走，玩家再走。走完轨迹后，影子留在最后一格，所以可以继续压住按钮。

回放时按 `Z`，玩家、影子、门和回放进度会退回上一回合。可以连续撤销，通关后按 `Enter` 前也能撤销最后一步。

想改玩法可以从 [`src/game.cpp`](src/game.cpp) 开始，三张地图和每回合的规则都在这里。[`src/main.cpp`](src/main.cpp) 用 raylib 处理界面和按键。[`tests/game_test.cpp`](tests/game_test.cpp) 验证三关都能按设计通关，也覆盖了开门时序、撤销和重开流程。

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
