# GoW 2018 离线参考索引

从工程根目录运行，使用 Windows x64 Python 3.11+ 和 Pillow 10.1+。脚本自动查找本机 Steam 库，也可用 `--game-dir` 或 `GOW_GAME_DIR` 指向含 `GoW.exe` 的可信游戏安装目录。仅加载该目录下的 `bink2w64.dll`，无需 FFmpeg、UE 编辑器或联网。

```powershell
python Tools/GoWUnpack
python Tools/GoWUnpack/verify.py
```

第一条命令重建同名产物。第二条命令独立读回全部 JPEG 和索引，成功后写出 `Saved/AgentChecks/GoWUnpack.json`。本工具针对本机 PC 小端版本的 129 个 KB2j 文件、16 个冰霜特殊招式和 Lua 5.2 单精度格式。换版本后应先复核数量和二进制布局。

## 读取结果

所有提取结果均位于已被 Git 忽略的 `Saved/Reference/GoW/`，约需 1.3 GiB。索引中的视频源路径相对游戏根目录，产物路径相对输出目录。二进制偏移均为从源文件开头计算的字节数。

| 文件 | 内容 |
| --- | --- |
| `index.json` | 视频路径、尺寸、帧率分数、帧数、时长、拼图采样帧号。16 项冰霜特殊招式按名称关联 WAD 和 AS 动画组。 |
| `frames/<视频名>/%06d.jpg` | 按 Bink 帧号从 1 开始，原分辨率 JPEG，质量 95，4:4:4，无水印。时间为 `(帧号 - 1) × fps_den / fps_num` 秒。 |
| `contact_sheets/<视频名>.jpg` | 每段取含首尾的 16 帧，按行排列，左下角标注帧号。 |
| `animations.json` | WAD 记录统计、ANM 组及内嵌片段。英雄 WAD 的 `stream_offset` 对应 `stream.groups[].offset`，已比对 AS 组头。片段时长按片段头 +92 的浮点值估算。 |
| `dcb.json` | 遍历 `exec/dc/pc_le` 各 DCB 的重定位表。每个命中符号保留所有 `[指针偏移, 字符串偏移]`，筛选范围为镜头、LuaHook、FrostSpecial。 |
| `camera.json` | DCB 镜头候选符号和引用次数、Lua 镜头脚本字符串、能静态确认的数值或布尔赋值 `assigned_literals`。同一字段可能对应多处赋值。 |
| `lua_states.json` | DCB 钩子引用计数、可定位的函数定义、按脚本分组的状态和钩子常量。可用同名符号查询 `dcb_hooks` 和 `definitions`，定义位置为脚本路径和起始行。 |

例如在 `index.json` 找到 `frostspecialaxebeam.bk2`，用其 `stream_offset` 查询 `animations.json` 的 AS 片段，再按 `sheet_frames` 定位原帧。名称匹配只能定位动画组，无法直接推定输入时点。

脚本只读游戏文件，不执行 Lua。除英雄和冰霜 WAD 外，还读取 `r_perm.wad` 中的公共 Lua 脚本。DCB 中的镜头候选包含预设名和部分关键词匹配项，可能含同名非镜头字段。Lua 索引只覆盖所读脚本的静态证据，动态注册、运行时覆盖值及实际调用顺序需另行核对。
