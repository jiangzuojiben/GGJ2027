---
name: ue-build
description: 构建 GGJ2027Editor，处理 UE 5.9 构建或 Live Coding 占用问题，或按要求打包 Win64 Development。
---
在 GGJ2027 根目录执行 `pwsh -File Tools/UE.ps1 Build`。引擎不在默认路径时指定 -EngineRoot 指向 UE_5.9。按首个 UBT、UHT 或编译错误定位根因。编辑器正在使用 Live Coding 时，若改动适合热编译，先查 LiveCodingToolset 实际接口。不要关闭用户未保存的编辑器。

需要打包时先检查 DefaultEngine.ini 入口地图和地图依赖，然后执行 `pwsh -File Tools/UE.ps1 Package`。核对 Saved/Packages 最新目录的可执行文件及 UAT 退出码。分别报告编译、烘焙、打包和实际启动结果。
