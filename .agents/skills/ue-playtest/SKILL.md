---
name: ue-playtest
description: 验证 GGJ2027 的 Unreal MCP、编辑器自动化测试和当前关卡 PIE 截图，排查测试失败。
---
从项目根目录运行 `python Tools/ue_checks.py Check`。若编辑器未启动，运行 `pwsh -File Tools/UE.ps1 Open`，等待项目加载和 Python 依赖安装完成。不要切换至默认的 8000 端口。

测试关卡时运行 `python Tools/ue_checks.py Play`。检查 Saved/AgentChecks 的新报告、画面和 Saved/Logs/GGJ2027.log 中同一时段的错误。画面全黑、错误世界或缺少视口都要说明。若已有 PIE，先确认是否可以中断。冒烟测试只验证启动、截图和停止，玩法变更应另测相应的输入与状态变化。
