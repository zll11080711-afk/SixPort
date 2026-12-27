# 物流塔 / Logistics Tower

[`v0.5.0`](https://github.com/zll11080711-afk/SixPort/tree/v0.5.0) · [与 v0.3.3 比较 / Compare](https://github.com/zll11080711-afk/SixPort/compare/v0.3.3...v0.5.0) · [插件清单 / Descriptor](SixPort.uplugin) · [MIT](LICENSE) · [FICSIT](https://ficsit.app/mod/SixPort)

一座发送塔调度六架无人机。把收发塔设为同一频道，就能跨地形运送固体或流体。

Each sending tower dispatches six drones. Pair towers on the same channel to move items or fluids across uneven terrain.

## 自 v0.3.3 以来 / Since v0.3.3

固体接收塔的六个出口可以独立筛选，最多接收六种物料。相同物料共用一个库存目标，旧塔沿用原有设置。流体接收塔仍然只收一种流体。  
Filter the six solid outputs independently. A tower accepts up to six item types and shares the stock target across outputs of the same type. Existing settings carry over. Fluid receivers still accept one fluid each.

队友可以配置四种塔的频道和库存。修复了客机看不到机队状态、重连后看不到设置以及无人机停靠错位的问题。  
Guests can configure all four tower types. Fleet status and saved settings are visible after reconnecting, and drones align with their docks again.

现在可以立即拆除发送塔。未交付的机载货物会丢失。要保留货物，请先选择「召回并暂停」，等卸货完成再拆。  
Dismantling a sender immediately discards undelivered cargo aboard its drones. Recall and pause the fleet, then wait for unloading before dismantling to keep the cargo.

## 版本与测试 / Version and testing

| 项目 / Item | 范围 / Scope |
| --- | --- |
| 源码 / Source | `SixPort` · `v0.5.0` |
| 清单声明 / Manifest | GameVersion `523335 \|\| 588266` · SML `>=3.12.1` |
| 原生编译 / Native builds | Windows x64 · Steam + Epic · Shipping |
| 实机范围 / Playtests | Steam 单机及本机双人联机。联机覆盖固体配送、流体配置和重连。<br>Steam single-player and local two-player sessions covering solid deliveries, fluid settings and reconnects. |

上述游戏测试使用 Steam CL 588266 和 SML 3.12.1。本次源码核对只编译 Windows 客户端，未在 Epic 客户端或专用服务器上实测。  
Gameplay checks used Steam CL 588266 and SML 3.12.1. Source verification covered Windows client builds. Epic gameplay and dedicated servers were outside that check.

FICSIT 页面与源码标签的版本可能不同。选用安装包时请核对版本号。  
The FICSIT listing may carry a different release. Check the version before installing.

## 源码导览 / Code map

- [`SPLogisticsTower.cpp`](Source/SixPort/Private/SPLogisticsTower.cpp) — 塔与库存 / Towers and inventories
- [`SixPortNetwork.cpp`](Source/SixPort/Private/SixPortNetwork.cpp) — 机队调度 / Fleet dispatch
- [`SPConsole.cpp`](Source/SixPort/Private/SPConsole.cpp) — 塔面板 / Tower panel
- [`SPRemote.cpp`](Source/SixPort/Private/SPRemote.cpp) — 联机操作 / Multiplayer actions

编译规则 / Build rules  
[`SixPort.Build.cs`](Source/SixPort/SixPort.Build.cs)

## 编译 / Build

按[开发环境指南](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html)准备匹配游戏版本的 CSS Unreal Engine 和 SML 工程。将仓库放在 SML 工程之外，确保工程中没有同名插件。将 `CSS_ENGINE` 指向引擎的 `Engine` 目录，`SML_PROJECT` 指向 `FactoryGame.uproject` 文件。在仓库根目录运行以下 PowerShell 命令。

Follow the [setup guide](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html) for the matching CSS Unreal Engine and SML starter project. Keep this checkout outside the project and remove duplicate references to the same plugin from the build. Set `CSS_ENGINE` to the engine’s `Engine` directory and `SML_PROJECT` to the full path of `FactoryGame.uproject`. Run PowerShell in the repository root.

```powershell
$Engine = $env:CSS_ENGINE
$Project = $env:SML_PROJECT
$Plugin = (Resolve-Path -LiteralPath './SixPort.uplugin').Path
$Spec = Get-Content -LiteralPath $Plugin -Encoding UTF8 -Raw | ConvertFrom-Json
$Modules = @($Spec.Modules | ForEach-Object { "-Module=$($_.Name)" })
foreach ($Target in 'FactoryGameSteam', 'FactoryGameEGS') {
    & "$Engine/Build/BatchFiles/Build.bat" $Target Win64 Shipping "-Project=$Project" "-Plugin=$Plugin" @Modules -BuildPluginAsLocal -NoUBTMakefiles -NoHotReloadFromIDE -WaitMutex -NoUBA -MaxParallelActions=4
    if ($LASTEXITCODE) { throw "$Target failed ($LASTEXITCODE)" }
}
```

原生模块输出到 `Binaries/Win64/`。上述命令只编译代码。游玩请使用对应版本的完整安装包。  
Compiled modules appear in `Binaries/Win64/`. These commands build native code only. Use a complete, matching distribution to play.

## 许可与资源 / License and assets

Ritian Zhao 的原创源码采用 [MIT 许可](LICENSE)。游戏、引擎、外部依赖和美术、音频资源各自遵循原有许可。  
Original code by Ritian Zhao is available under the [MIT License](LICENSE). The game, engine, external dependencies, artwork and recordings retain their respective licenses.

资源文件单独分发，参见[资源路径清单](ASSETS.md)。  
Assets are distributed separately. See the [asset inventory](ASSETS.md).
