---
name: ggj-project
description: 在 Unreal Assistant 或 Unreal MCP 中核对 GGJ2027 工程并检查当前关卡和工具链。
---
确认初始化元数据 projectFile 是目标 GGJ2027.uproject。先查 EditorToolset.EditorAppToolset.IsPIERunning，记录当前世界、地图及选中的对象。若已有游戏会话，保留该会话。

通过 ToolsetRegistry.AgentSkillToolset.ListSkills 取实际路径。蓝图编辑先读取 BlueprintBasicsSkill，PCG 编辑先读取 Skill_PCGGraphGeneration。先列出将修改的包，再按任务编辑并编译，报告错误和新产生的脏包。

需要验证当前地图时，可从项目根目录运行 python Tools/ue_checks.py Play，检查 Saved/AgentChecks 的报告和截图。没有文件工具时，用 StartPIE、SceneCaptureToolset.CaptureGameViewport 和 StopPIE 完成等效检查。只结束自己创建的会话。
