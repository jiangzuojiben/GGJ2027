# E-01-T3 角色批量导入

在工程根目录运行。输入为用户提供的 FBX 和基础色贴图。此工具不读取游戏安装目录，也不解析 WAD、AS、LODPACK 或 TEXPACK。前序参考索引不包含蒙皮权重、贴图像素或逐骨关键帧，不能作为 FBX 输入。

```powershell
pwsh -File Tools/UE.ps1 Build
pwsh -File Tools/UE.ps1 Open
python Tools/ue_mcp.py
python Tools/CharacterImport --smoke
python Tools/CharacterImport --check Saved/CharacterSource/batch.json
python Tools/CharacterImport --import-batch Saved/CharacterSource/batch.json
python Tools/CharacterImport --inspect
```

构建前检查 Live Coding 锁。除离线的 `--check` 外，导入工具依赖本工程 8028 端口的 UE 5.9 编辑器。启动完成、退出 PIE 且没有未保存包时才可执行。建议在新开的编辑器中做 `--smoke`，它使用引擎测试 FBX 和棋盘格，在一次性随机目录中保存并检查测试包，结束时通过编辑器删除该目录。删除测试对象可能影响撤销历史。测试件不计入正式资源。

## 清单

下面的 JSON 仅示意字段。骨名、偏移、朝向、比例和轨迹数值均为示例，须按实际输入测量。每个模型用一个 FBX，动画每个文件只含一条片段。所有路径相对清单目录，文件须在该目录树下。补全至少 20 条不同的 Combat 和至少 1 条 Locomotion 后才能通过检查。

```json
{
  "meshes": {
    "Hero": {"file":"hero.fbx","kind":"skeletal","color":"hero.png","rotation":[0,0,0],"scale":1},
    "Enemy": {"file":"enemy.fbx","kind":"skeletal","color":"enemy.png","rotation":[0,0,0],"scale":1},
    "Axe": {"file":"axe.fbx","kind":"static","color":"axe.png","rotation":[0,0,0],"scale":1,
            "socket":{"bone":"hand_r","offset":[0,0,0],"rotation":[0,0,0]}},
    "Shield": {"file":"shield.fbx","kind":"skeletal","color":"shield.png","rotation":[0,0,0],"scale":1,
               "socket":{"bone":"lowerarm_l","offset":[0,0,0],"rotation":[0,0,0]}}
  },
  "clips": [
    {"file":"walk.fbx","name":"Walk","group":"Locomotion","root_motion":true,"delta_cm":[100,0,0],"tolerance_cm":1},
    {"file":"guard.fbx","name":"Guard","group":"Combat","root_motion":false,"delta_cm":[0,0,0],"tolerance_cm":1}
  ]
}
```

导入时开启场景轴系与单位转换，目标为 UE 的 X 前、Y 右、Z 上，长度用厘米。旋转数组依次为 Roll、Pitch、Yaw，单位为度。所有动画复用 Hero 的骨架、额外旋转与统一缩放。AxeSocket、ShieldSocket 为主角网格上的挂点，偏移相对指定骨骼。每个模型的全部材质槽使用同一张 PNG 或 TGA 基础色图，适合已合并 UV 的输入。

脚本只向尚不存在的 `/Game/ActionRPG/Assets/GoW` 导入。验证通过后逐包保存。若中途失败，检查报告和编辑器中的本批对象，脚本不会自动删除正式目录或覆盖重跑。输出位于 `Saved/AgentChecks/E01T3-*.json`。导入报告记录源文件 SHA-256、挂点、片段时长和各采样帧根骨局部 XYZ 与偏航角。位移检查使用末帧减首帧的 XYZ，与清单预期取欧氏距离。引用检查覆盖资产注册表列出的 /Game 硬、软包依赖。

导入后在编辑器逐片检查参考姿态、身高、朝向、脚底接地、手与握柄贴合、盾牌朝向和根轨迹。对照源文件检查转身弧线、位移峰值与蒙皮拉伸。仅通过起止位移检查无法判定整段无畸变。
