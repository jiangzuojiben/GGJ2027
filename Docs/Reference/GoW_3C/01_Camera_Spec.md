# 新战神（GoW 2018）越肩 3C 镜头规格与 UE 5.9 GameplayCameras 映射（01_Camera_Spec）

> **文档定位**：GGJ2027 母单 `E-01`（新战神 3C 与利维坦之斧战斗切片）镜头子系统权威参考规格。  
> **证据来源**：T1 解包数据 `Saved/Reference/GoW/camera.json`（388 条 DCB 镜头引用、71 份 Lua 镜头脚本）、`dcb.json`、`lua_states.json`，以及 T1 24 fps 抽帧图集 `Saved/Reference/GoW/frames/`。  
> **数据口径**：凡标注 `[DCB/Lua 实测]` 均为 `r_perm.wad` / `exec/dc/pc_le/*.dcb` 静态解析确认值；凡标注 `[抽帧观估/UE复刻目标]` 为基于 24 fps 技能演示视频构图测算及 UE 5.9 `GameplayCameras` 工程化落地目标值。

---

## 1. 一镜到底（One-Shot）越肩构图核心原则

新战神（God of War 2018）采用全程无剪辑、低机位、偏右肩（Over-The-Shoulder, OTS）紧贴镜头设计，与传统高速 ACT 的远景上帝视角存在本质差异：

1. **视觉重心与肩偏（Shoulder Framing）**：
   - 正常导航与近战状态下，奎托斯位于屏幕 **左 1/3 偏下**（角色颈部/左肩对齐视口横轴约 `0.36–0.42` 处），右侧留出约 60% 视野用于观察主攻方向、利维坦之斧挥舞轨迹与投掷落点。
   - DCB 解包中确认的核心骨骼追踪目标点：`CamTarg_HeroNeck`（5 处引用）、`CamTarg_HeroLeftWrist`（4 处引用）、`CamTarg_HeroNose`（2 处引用），敌方主追踪点为 `JOHead1`（见 `camera_basicenemyframing_b.lua`、`camera_elevationupdate.lua`）。
2. **焦段分层（Focal Length / FOV Tiers）**：
   - `cameranavigationlibrary.lua` 与 `camera.json` 中显式存在按等效焦段命名的镜头预设族：`PLYR_Nav_Close_26mm`（43 次引用 `FT` 变体）、`PLYR_Nav_Wide_22mm`、`PLYR_Nav_Wide_21mm`、`PLYR_Nav_Wide_18mm`，对应 35mm 全画幅等效水平 FOV 约 `69°`（26mm 紧凑叙事）→ `78°–82°`（22mm/21mm 标准探索与战斗）→ `90°`（18mm 宽景/大场面）。
   - `camera_elevationupdate.lua` 实测动态 FOV 切换字面量覆盖 `[60.0°, 81.0°, 100.0°]`，验证了标准战斗态 FOV 锚定在 **70°–81°**、瞄准态收紧至 **55°–60°**、大型 Boss 俯仰拉远可达 **85°–100°**。
3. **无硬切混合（Camera Stack & Ease Blending）**：
   - 所有镜头态通过 `Camera.SubmitCameraByName` 按 `Priority` 压栈混合，配合 `EasingLibrary`（`Quad` / `Cubic` + `InAndOut`）及 `CameraSequencer` 对 `Distance`、`AngleOfView`、`PlayerFrame.{Top,Bottom,Left,Right}`、`TiltUp/TiltDown`、`PanLeft/PanRight`、`Roll`、`FStop`、`FocusDistance` 做连续插值。

---

## 2. 镜头状态矩阵与解包参数总表

| 镜头态（State） | GoW 2018 原生预设 / 脚本 `[DCB/Lua 实测]` | 臂长 Distance (m) | 水平 FOV / 等效焦段 | 肩偏 SocketOffset (Right / Up, cm) `[UE复刻目标]` | 俯仰限制 Pitch / Tilt | 景深 / 震动 / 阻尼特征 | 触发条件与优先级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **探索静止（Nav Idle）** | `PLYR_Nav_Base_Idle` (`Priority=2.0`)、`PLYR_FreeRoam_Idle` | `2.4–2.7 m` `[观估]` | `72°–76°` (~24mm) | Right `+42`, Up `+158` | Pitch `-55° ~ +50°` | `FSE_sway_SlopIdle`（258 次引用，低频手持呼吸感） | 无战斗威胁且左摇杆速度 < 阈值 |
| **探索慢跑（Nav Jog）** | `PLYR_Nav_Base_Jog` (`Priority=3.0`)、`PLYR_FreeRoamJog` | `2.6–2.9 m` `[观估]` | `75°–78°` (~22mm) | Right `+45`, Up `+155` | Pitch `-55° ~ +50°` | `FSE_sway_SlopAnxt_Jog`（52 次引用）、轻微脚步节奏 | 导航态持续移动 |
| **疾跑（Spartan Sprint）** | `PLYR_Nav_Wide_22mm_Jog` + `FSE_SWAY_RUN_SPRINT` | `2.9–3.2 m` `[观估]` | `80°–84°` (+5° 动态拓展) | Right `+38`, Up `+150` | Pitch `-45° ~ +40°` | `FSE_SWAY_RUN_SPRINT`（7 次引用）+ `FSE_SWAY_SPRINT_INTENSE` | L3 疾跑态 (`BrutalRunF`) |
| **近战基础（Combat Base）** | `CBT_Nav_Near` (`Priority=1.0`)、`CBT_Nav_Near_Assist` / `CBT_Nav_Far_Assist` | `2.8–3.3 m` `[观估]` | `78°–82°` (`81.0°` 实测锚点) | Right `+48`, Up `+162` | Pitch `-50° ~ +45°` | `camera_navattackdamping.lua` 攻击/格挡时动态调高 `BoomDamping` | 进入战斗 (`TargetingPlayerCount > 0`) |
| **近身强压 / 大体格 Framing** | `CBT_SuperClose_Far`、`CBT_Nav_Far_Assist_LargeCreature`、`camera_closeenemyframing.lua` | `3.2–4.6 m` (`[3.2, 4.6]` 实测) | `81°–100°` `[实测]` | Right `+50`, Up `+165`, `PlayerFrame.Top/Bottom = -0.2` | `ElevationAdjust` 自动抬升俯仰 | 检测 `IsLargeCreature` / `FrontAngle` 动态拉远并调整 `PanLeft/PanRight` | 近身反震或大型敌人 (`Troll/Golem/Jotunn`) |
| **举斧越肩瞄准（Aim OTS）** | `AIM_Default`（11 次引用）、`camera_aiming.lua`、`camera_aimingcombat.lua` | **`1.50 m`** `[Lua 实测]` | `56°–60°` (`60.0°` 实测) | Right `+58`, Up `+166`（紧贴右肩，准星居中） | 继承输出 `TiltUp/TiltDown`，取消时还原 `initial` | `FSE_sway_SlopZoom`（10 次引用）/ `SlopZoom_Heavy`（16 次）；动态 `FStop`/`FocusDistance` | 按住 L2 (`HasMarker("Aiming")`)；高优先级压栈 |
| **瞄准回收（Aim Recall）** | `AIM_Default_Recall`、`AIM_Default_FocusCamera` | `1.55–1.75 m` `[观估]` | `60°–64°` | Right `+56`, Up `+165` | 保持瞄准俯仰 | `FSE_SWAY_AXE_SUMMON`（2 次引用）+ 接斧瞬间 3f 轴向微震 | 瞄准态按 △ 召唤回手 |
| **闪避与翻滚（Evade / Dodge）** | `CBT_Dodge` (`Priority=1.0`) + `LuaHook_EvadeRecenter` | `3.0–3.4 m` (+0.3m 缓冲) | `80°–84°` | Right `+45`, Up `+155` | **强制 `CancelRecenter`** `[Lua 实测]` | 降低横向刚度允许角色在框内瞬时位移再弹性回中 | 轻按/双击 X 闪避时解除自动回中冲突 |
| **180° 快速转身（Quick Turn）** | `camera_180attack.lua` + `LuaHook_cam180RecenterViaDriver` | 保持当前臂长 | 保持当前 FOV | 保持当前肩偏 | `OrbitConstraint.RotationMax`: **`0.0° → 360.0° → 0.0°`** `[Lua 实测]` | 约 `0.28–0.35s` 疾速甩镜 180° 接回锁定 | 按下 ↓ 或 L3+↓ (`DownDown/L3Down`) |
| **冰霜重符文砸地（Runic Frost Slam）** | `camera_frostslam.lua`（5 次 DCB 引用） | **`4.25 m`** `[Lua 实测]` | `82°–86°` | Right `+35`, Up `+175` | **`Pitch = -8.0°`, `TiltUp = 8.0°`, `TiltDown = 8.0°`** `[Lua 实测]` | 持续 `Duration = 2.0s` `[实测]`，落地触发 `FSE_SHAKE_FROSTSLAM` | 触发 `FrostSpecialAxeLeap` (L1+R2) |
| **处刑者顺劈（Executioner Cleave）** | 战斗特写压栈（`axe_tier01_melee_node01_subnode01` `#074–#096`） | `1.85–2.10 m` `[抽帧观估]` | `62°–66°` | Right `+32`, Up `+156`（略向角色中轴推近） | 俯角微倾 `-4° ~ -6°` | 嵌斧 10f@24fps 重顿帧 + `FSE_SHAKE_GENERIC_LARGE` | Hold R2 命中人形敌人进入嵌斧处决段 |

---

## 3. 自动回中（Recenter）与输入对抗规则 `[camera/main.lua 实测]`

新战神在没有传统强制锁定的情况下仍能维持极佳的近战指向性，核心依赖 `r_perm.wad` 中 `camera/main.lua` 定义的四套参数化 `Camera.Recenter` 钩子：

| Lua Hook 名称 | 触发时机 | TimeDuration (s) | 触发死区（Trigger） | 回中目标（Return） | 锁定期 LockRecenter | 核心设计意图 |
| --- | --- | --- | --- | --- | --- | --- |
| `LuaHook_RecenterAttackYaw`（45 次 DCB 引用） | 常规近战挥击 | **`1.20 s`** | Left `+35.0°` / Right `-35.0°` | Left `+30.0°` / Right `-30.0°` | `0.0 s`（`HoldOrientation=1.0`） | 仅当玩家攻击朝向与镜头水平夹角超过 ±35° 时柔和回拉至 ±30° 边缘，绝不粗暴抢夺右摇杆控制权；受 UI 开关 `GetUserAttackRecenter` 控制。 |
| `LuaHook_RecenterAttack` | 攻击俯仰修正 / 大型敌人 | **`0.80 s`** / **`2.00 s`** | Pitch Down `-32.0°` / Up `+28.0°` | Down `-18.0°/+8.0°` / Up `-5.0°/+10.0°` | **`0.20 s`** | 避免连续近战时镜头卡死在极端仰角或俯角，同时对 Troll 等高大体格放宽仰角。 |
| `LuaHook_RecenterAimTrack` | 越肩瞄准微跟踪 | **`0.40 s`** | Left `+6.0°` / Right `-6.0°` | Left `+4.0°` / Right `-4.0°` | `0.0 s`（`HoldOrientation=1.0`） | 瞄准态极小角度微辅助，保证利维坦之斧抛物线准星稳定吸附但不产生眩晕感。 |
| `LuaHook_EvadeRecenter` | 任意闪避触发 | 即时 | — | `Camera.CancelRecenter()` | — | **核心手感铁律**：一旦玩家闪避，立即中止一切正在进行的自动回中，保证闪避后视角绝对忠于玩家右摇杆意图。 |
| `LuaHook_LockCamera` | 特殊交互/强演出 | **`0.50 s`** | `PitchRange=0, YawRange=0` | `±180° / ±90°` | **`1.0 s`** | 仅用于强演出或环境交互锁镜，普通战斗禁止滥用。 |

**右摇杆接管与输入阻尼（`camera_navattackdamping.lua` + `camera_enemyassist.lua`）**：
- `camera_navattackdamping.lua` 持续读取 `CorrectedLeftStick` 与 `CorrectedRightStick`，在角色具有 `Attacking` 或 `Blocking` Marker 时动态调节 `BoomDamping`，抑制攻击位移带来的镜头抖动。
- `camera_enemyassist.lua` 在玩家推右摇杆或进入攻击态时通过 `EaseEverything(Quad/Cubic)` 平滑插值 `OrbitConstraint.YawRange`，防止镜头辅助与玩家手动转镜打架。

---

## 4. 镜头震动、手持晃动与穿墙防遮挡规则

### 4.1 震动与手持晃动层级（`shakelibrary.lua` & DCB `FSE_*` 实测）

| 层级 | GoW 2018 原生标识 | 参数特征 `[Lua 实测]` | 对应战斗事件 |
| --- | --- | --- | --- |
| **L0 常驻呼吸（KeepAlive / Slop）** | `FSE_sway_SlopIdle` (258)、`FSE_sway_SlopMild` (84)、`FSE_sway_SlopZoom` (10) | 低频 Perlin 位置/旋转漂移（幅度 < 0.3°） | 静止、行走、瞄准呼吸感；受 `UI.GetUserShakeStrength` 缩放 |
| **L1 轻度反馈（Small）** | `FSE_SHAKE_GENERIC_SMALL` + `FFB_SMALL`、`FSE_SWAY_AXE_SUMMON` | `duration ~ 0.3–0.5s`, `tweenIn=0.0s`, `tweenOut=0.3s` | 轻击命中、格挡轻击、利维坦之斧接手回弹 |
| **L2 中度冲击（Medium）** | `FSE_SHAKE_GENERIC_MEDIUM` + `FFB_MEDIUM`、`FSE_SWAY_AXE_CHARGE` | `duration ~ 0.5–0.6s`, `tweenOut=0.3s` | 轻击第 3 段、空手重盾击、破防撞击、弹反成功 |
| **L3 重度爆发（Large / Giant）** | `FSE_SHAKE_GENERIC_LARGE/GIANT`、`FSE_SHAKE_FROSTSLAM` | `duration ~ 1.15–1.40s`, `tweenOut=0.3–0.5s` | R1-4 寒霜终结砸地、处刑者顺劈、疾跑跃砸、弹反重爆、冰霜重符文 |

### 4.2 碰撞与视锥遮挡检测（`collisioncheck.lua` & `cameralibrary.lua`）
- **墙体碰撞（SpringArm / Boom Push-In）**：`collisioncheck.lua` 使用 `World.RaycastCollision`（`CollidesWith = -1.0`，忽略 `kGT_NoTargetThru` 透明/可穿透材质标记）从角色锚点向期望机位探测；遇墙快速推入（缩短 `Distance`），离墙缓速回弹，防止镜头在墙角高频抽搐。
- **离屏威胁提示（Off-Screen Indicators）**：因越肩窄视角视野盲区大，`heroa00/main.lua` 内置 `OffScreenRingUpate` 与 `ANM_indicator` / `ANM_indicatordanger` / `ANM_indicatorranged` 三级环向指示器（白=靠近、黄=近战攻击、红=不可格挡/远程）。
- **视锥渗透度（View Penetration）**：`cameralibrary.lua` 通过 `GetViewPenetration` 将屏幕划分为 `kTopHalf / kBottomHalf / kLeftHalf / kRightHalf` 四象限，用于判定敌方是否被遮挡或贴边，从而驱动 `camera_basicenemyframing.lua` 触发宽景 `submitCombatWideShot`。

---

## 5. UE 5.9 GameplayCameras 架构映射蓝图（供 E-01-T3 直接落地）

```mermaid
flowchart LR
    Input["Enhanced Input\n(Look / Aim L2 / Sprint L3 / QuickTurn)"] --> Director["GoW Camera Director\n(UGameplayCameraComponent)"]
    Tags["GAS State Tags\n(Combat / Aiming / Blocking / Evading / Runic)"] --> Director

    Director --> RigNav["CameraRig_GoW_Nav\n(2.6m, FOV 76°, R+44cm)"]
    Director --> RigCombat["CameraRig_GoW_Combat\n(3.0m, FOV 80°, R+48cm)"]
    Director --> RigAim["CameraRig_GoW_Aim\n(1.5m, FOV 58°, R+58cm)"]
    Director --> RigRunic["CameraRig_GoW_FrostSlam\n(4.25m, FOV 84°, Pitch -8°)"]
    Director --> RigCleave["CameraRig_GoW_Cleave\n(1.95m, FOV 64°, R+32cm)"]

    RigNav & RigCombat & RigAim & RigRunic & RigCleave --> BlendStack["Camera Rig Blend Stack\n(Smoothstep / Cubic Transitions)"]
    BlendStack --> PostNodes["Global Post-Process Nodes\n(Occlusion Push-In / Recenter Yaw ±35° / Perlin Sway / Shake)"]
    PostNodes --> Output["Player Camera Manager Output"]
```

### UE 5.9 关键节点与参数落地清单
1. **Camera Rig 分层**：在 `GameplayCameras` 插件中构建 `CameraAsset_GoW_Hero`，挂接 5 个独立 `CameraRig`（`Nav`、`Combat`、`Aim`、`Runic_FrostSlam`、`Cleave_Close`），由自定义 `UGoWCameraDirector` 根据 GAS GameplayTag（`State.Combat.Aiming`、`State.Combat.InCombat`、`State.Action.RunicSlam`、`State.Action.Evading`）动态激活并自动平滑混合。
2. **Boom & Shoulder Offset**：使用 `BoomArmCameraNode` + `OffsetCameraNode` 实现右肩偏移（`Y = +44 ~ +58 cm`，`Z = +155 ~ +166 cm` 相对胶囊体底面），瞄准切换过渡时长 `0.25–0.30s`（对应抽帧 `axe_tier01_throw_node01_subnode03` `#016–#022` 实测 7f@24fps = `292ms`）。
3. **180° Quick Turn 节点**：在 Director 层拦截 `IA_QuickTurn180` 输入，锁定 0.30s 期间驱动 `InputAccumulator` 注入 `±180°` Yaw 曲线（EaseInOutCubic），完成后立即释放 `OrbitConstraint` 交还手动控制。
4. **震动与顿帧解耦**：近战命中触发 Hitstop（通过 `CustomTimeDilation` 仅冻结攻击者与受击者骨骼/位移，**不冻结**相机震动计时器），使 `LegacyCameraShake` / `GameplayCameraShake` 在顿帧期依然以真实时间（Unscaled DeltaTime）输出清脆的冲击感。
5. **自动回中安全阀**：攻击触发 `RecenterAttackYaw`（死区 ±35° → 回拉至 ±30°，时长 1.2s），并在收到右摇杆非零输入或 `State.Action.Evading` 标签时立即调用 `CancelRecenter`。
