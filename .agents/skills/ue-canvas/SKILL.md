---
name: ue-canvas
description: 检查 GGJ2027 的 Unreal Canvas Bridge、本地分割和深度模型及生成服务连接，定位 Canvas 启动或模型缺失。
---
从项目根目录运行 `pwsh -File Tools/Canvas.ps1`，核对服务版本、模型文件校验以及 GGJ2027 编辑器日志。若有缺失，在当前引擎的 Unreal Canvas 面板检查安装状态。按需运行 `pwsh -File Tools/Canvas.ps1 -InstallMissing` 修复本地模型。

打开 Tools > Unreal Canvas 后运行 `python Tools/ue_canvas.py`。Meshy 官网账号使用 ggj.meshy 扩展提供的 Meshy Direct，内置同名模型走 Scenario。扩展源码与安装包位于 Tools/Canvas。区分服务器启动、模型文件完整、实际推理和服务商鉴权。只有实际运行成功的环节才报告通过。生成前确认服务商、素材授权和费用范围。不要从聊天或项目文件收集密钥。
