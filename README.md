# 物流塔 / Logistics Tower

[在 FICSIT 安装 · Install on FICSIT](https://ficsit.app/mod/SixPort) · [v0.3.3 发布记录 · Release notes](https://ficsit.app/mod/SixPort/version/D4YCqks9EtnYGA) · [MIT](LICENSE)

一座发送塔调度六架无人机，向多个接收塔配送货物。0.3.3 调整了起降和装卸时的位置，还修复了离开视野后飞机模型留在接收塔的问题。

One dispatch tower manages six drones across multiple receiving towers. This release fixes docking alignment and stale drone models at distant receivers.

## 版本 / Release

| 项目 / Item | 值 / Value |
| --- | --- |
| Mod Reference | `SixPort` |
| 发布版本 / Version | 0.3.3 |
| 发布包平台 / Shipped targets | Steam |
| 实机验证 / Playtested | Steam Windows · CL 588266 · SML 3.12.1 · 单人 / Single-player |

## 源码导览 / Code map

- [`SixPortNetwork.cpp`](Source/SixPort/Private/SixPortNetwork.cpp) — 航班调度与飞行更新 / Flight scheduling and movement
- [`SPStationInventory.h`](Source/SixPort/Private/SPStationInventory.h) — 货物与库存 / Cargo and inventory
- [`SPVisual.cpp`](Source/SixPort/Private/SPVisual.cpp) — 起降和装卸表现 / Docking and transfer visuals
- [`SixPort.Build.cs`](Source/SixPort/SixPort.Build.cs) — 编译依赖 / Module dependencies

## 资源范围 / Assets

仓库只含原生代码和插件清单。完整运行时需要单独的模型、材质、图标或音频。参见[资源路径清单](ASSETS.md)。游玩请通过上方的 FICSIT 链接安装对应版本。

The native module can be compiled separately. The [asset inventory](ASSETS.md) lists the content omitted from this repository. Use the FICSIT release to play with the complete assets.

## 编译原生模块 / Build the native module

按照[开发环境指南](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html)准备与目标游戏版本匹配的 CSS Unreal Engine 和 SML 工程。本次使用 SML 3.12.1。将仓库放在 SML 工程之外，避免重复加载同名插件。

Use the [modding setup guide](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html) to prepare a matching CSS Unreal Engine and SML starter project. Keep this checkout outside the starter project and avoid duplicate copies of the plugin.

**物流塔 0.3.3 的编译设置**

编译前，在 [SixPort.Build.cs](Source/SixPort/SixPort.Build.cs) 构造函数的 `PCHUsage` 赋值后加一行 `bUseUnity = false;`。这会让引擎单独编译物流塔的每个源文件，避免两个界面模块的 `Language` 和 `Translate` 同名函数在合并编译时报 C2668。仓库保留了 0.3.3 发布时的原始构建文件。此设置只作用于 SixPort。

**Build setting for Logistics Tower 0.3.3**

In the constructor in [SixPort.Build.cs](Source/SixPort/SixPort.Build.cs), add `bUseUnity = false;` immediately after the `PCHUsage` assignment. This compiles each source file separately for SixPort. Combining them can make calls to `Language` and `Translate` ambiguous (C2668). This repository preserves the original 0.3.3 build rules.

在仓库根目录运行 PowerShell。将前两行改为本机安装路径。  
In PowerShell, set the first two paths for your machine and run from the repository root.

```powershell
$Engine = 'C:/dev/UnrealEngine-CSS/Engine'
$Project = 'C:/dev/SatisfactoryModLoader/FactoryGame.uproject'
$Plugin = (Resolve-Path './SixPort.uplugin').Path
$Target = 'FactoryGameSteam'
& "$Engine/Build/BatchFiles/Build.bat" $Target Win64 Shipping "-Project=$Project" "-Plugin=$Plugin" "-Module=SixPort" -BuildPluginAsLocal -NoUBTMakefiles -NoHotReloadFromIDE -WaitMutex -NoUBA
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
```

Epic 的编译目标为 `FactoryGameEGS`。生成的模块在 `Binaries/Win64/` 下。编译结果与上表的发行及实机验证范围分开记录。

Set `$Target` to `FactoryGameEGS` to compile the Epic module. Look for build output under `Binaries/Win64/`. The table above records the original distribution and playtest coverage.

## 许可 / License

本仓库的原创代码使用 [MIT 许可证](LICENSE)。游戏、引擎和外部依赖各自遵循原有许可。

Original source code in this repository is available under the [MIT License](LICENSE). Satisfactory, the engine and external dependencies retain their respective licenses.
