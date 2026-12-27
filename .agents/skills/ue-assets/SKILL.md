---
name: ue-assets
description: 通过 UE 5.9 MCP 编辑 GGJ2027 的蓝图、Widget、场景或 PCG 图，并检查资产引用和编译结果。
---
核对工程后，从 ToolsetRegistry.AgentSkillToolset.ListSkills 获取技能路径。蓝图先用 GetSkills 读 BlueprintBasicsSkill，PCG 读 Skill_PCGGraphGeneration。调用 describe_toolsets 确认工具和参数。先取资产依赖、图和相关默认值，再做局部改动。

- 蓝图使用 BlueprintToolsets.BlueprintToolset 的 ListGraphs 和 CompileBlueprint，Widget 另检查 UMGEditor.WidgetBlueprintEditorSubsystem 和输入焦点。
- 关卡先取当前世界和关卡，避免写入引擎模板。PCG 先列出原生节点，核对数据类型与生成范围，在小区域验证密度。
- 批量操作用 PythonScriptingTools.read_me 和 execute_python。先在少数对象上验证，输出修改清单。只保存本次改动，并给出包路径和编译结果。
