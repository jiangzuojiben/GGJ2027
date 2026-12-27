# GGJ2027

UE 5.9 项目。先读任务涉及的 Source、Config、Docs 和现有资产。设计仍在迭代，Docs 中的玩法建议不代表已经决定采用某个模板。

- 从工程根目录运行 `python Tools/ue_mcp.py`，确认本机 8028 返回此目录的 GGJ2027.uproject。8000 可能属于其他窗口。不要跨项目写资产。
- 使用 UE 的 list_toolsets、describe_tools 和 call_tool 查询实际可用工具。按顺序调用，同一个编辑器一次只跑一项操作。资产用 UE 编辑器 API 修改。
- 先检查 PIE 和未保存资产。保留用户会话和未保存工作。只保存本次任务的资源。把临时截图、测试报告放进 Saved/AgentChecks。
- 连续调用 Python 前先读 PythonScriptingTools.read_me。修改 PCG 图前用 AgentSkillToolset.GetSkills 读取 Skill_PCGGraphGeneration。
- 工程脚本入口为 `pwsh -File Tools/UE.ps1`，支持 Build、Open、Check、Play、Look、MetaHuman、Fab 和 Package。Look 使用 Tools/AgentLook.json 的固定机位并记录 Live Debug View 查询结果。完整构建前留意 Live Coding 锁。报告实际跑过的检查与未验证项。
- 可用 KnowledgeBaseToolset 查询 GGJ2027 别名下的 Docs 文档。使用 MetaHuman 之前运行 `pwsh -File Tools/UE.ps1 MetaHuman`，确认核心数据和 MetaHumanToolset 已就绪。不要绕过核心数据检查。
- 使用 Fab Agent（FabToolset）前运行 `pwsh -File Tools/UE.ps1 Fab` 核对工具集注册、接口与登录状态。安装 Fab 资产或代码插件前须有明确授权，不在对话或文件中收集账号凭证。
- Canvas 在本地做检查。服务商密钥保留在用户设置。上传资产及付费生成须有明确授权。
