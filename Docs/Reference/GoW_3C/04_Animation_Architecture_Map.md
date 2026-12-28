# 新战神（GoW 2018）动画系统架构解包图谱与 UE 5.9 UAF / Motion Matching 映射（04_Animation_Architecture_Map）

> **文档定位**：GGJ2027 母单 `E-01` 角色动画架构蓝图。基于 T1 解包的 `Saved/Reference/GoW/animations.json`（18 份 WAD、920 个动画组、**7,363 条原生动画片段**）与 `lua_states.json`，完整还原 GoW 2018 主角动画分层拓扑，并给出 UE 5.9 **UAF（Unreal Animation Framework）+ Pose Search / Motion Matching + Motion Warping + Control Rig** 的工程化映射方案。

---

## 1. GoW 2018 原生主角动画资产拓扑 `[animations.json 实测]`

从 `r_heroa00.wad`、`r_heroa00.as` 及 16 份 `r_frostspecial*.wad` 解析出的主角动画资产呈现清晰的 **“常驻核心 WAD + 按需流送 AS + 独立武器骨架 + 独立符文模块”** 四层结构：

| 资产容器 | 解包组数 / 片段数 `[实测]` | 存储策略 | 承载内容 |
| --- | --- | --- | --- |
| `r_heroa00.wad :: ANM_heroa00` | 354 组（含 `default` 1,973 片段与大量混合子组） | 常驻内存（Resident） | 全部核心移动（Walk/Jog/Run/Sprint/Start/Stop/AimWalk）、斧/空手/盾基础连招、格挡弹反、6向闪避翻滚、180°转身、武器拔收、全局召唤、手势/呼吸/表情混合 |
| `r_heroa00.as`（流送流） | 447 组 / 3,774 片段 | 按关卡/场景/招式按需流送（Streamed） | 16 个冰霜符文（`FrostSpecialAxe*`）主角动作、敌种专属处决（`csBrawler/Traveler/Fanatic/FlyerAxeCleave*`）、Boss 交互、环境攀爬/搬运/台词口型 |
| `r_heroa00.wad :: ANM_axe00` | 9 片段 | 武器独立骨架常驻 | 利维坦之斧自身冰霜充能/消退与动能材质动画（`Axe_Ice_ONOFF`、`Axe_Momentum_ON/OFF`、`Axe02_Ice01_Level2*`） |
| `r_heroa00.wad :: ANM_kratosshield00` | 9 片段 | 武器独立骨架常驻 | 守护者之盾机械展开/折叠（`kratosShield00_ON` 3.10s / `kratosShield00_OFF` 1.00s、`DefBlockEnter03` 0.67s / `DefBlockExit03` 0.50s） |
| `r_frostspecial*.wad` (16 份) | 48 片段 | 装备该符文时动态挂载 | 符文专属冰霜冲击波/风场/裂地贴花骨架动画（如 `r_frostspecialaxeleap.wad` 中的 `ANM_att_axeheavy_fs_slam`、`ANM_axe_frost_decal`） |

---

## 2. GoW 2018 五大核心动画架构机制（实证还原）

### 2.1 移动混合树：`Strafe Front-Bias` × `CameraFacingDelta` × `DampingPadDirection`
解包 `ANM_heroa00` 的移动组命名暴露了 GoW 2018 地面移动的核心状态图：
- **起跑（`Axe_Walk_Start` / `Axe_Run_Start`）**：3 层嵌套 Tag Blend：
  1. `DampingPadDirection Tag Blend`（平滑摇杆方向）
  2. `CameraFacingDelta Blend`（`0° / 90L / 90R / 180L / 180R` 角色当前朝向与期望方向夹角）
  3. `CharacterStrafeGamepadFrontBias Blend`（前向/后向平移偏置：`f / lf / rf / b / lb / rb`）
- **巡航循环（`Movement`）**：按步态拆分为 `Walk`（2.233s）、`Jog`（1.467s/1.500s）、`Run`（1.467s/1.500s）三档，每档再通过 `CharacterStrafeFrontBias Tag Blend` 分成 `Forward (f/lf/rf)` 与 `Backward (b/lb/rb)` 两个 3 向混合空间；另有高速 `BrutalRunF`（1.167s，带 `60L/60R` 弯道倾身）与 `AimWalk`（2.533s，4 向正交平移）。
- **急停与急转（`Axe_Walk_Stop` / `Axe_Run_Stop` + `navbranchlogic.lua`）**：按左右支撑脚区分停步（`navaxerunfstoplfoot` / `navaxewalkfstoprfoot`），配合 `LuaHook_PlantTurnBranches` / `LuaHook_CombatNavStop` 触发重踏步急转，确保“每一步都有重量感且不滑步”。

### 2.2 全近战三层俯仰叠加（Base + Additive Up + Additive Down）
检查 `attAxeLightCombo01Blend` ~ `04Blend`、`attAxeDelayComboHeavy01/02`、`attAxeLightCombo03Recall`、`attShieldComboLightL01` ~ `L04a`、`attAxeSpecialBeamLoop` 等几乎全部核心招式，发现它们共享**完全一致的三层结构**：
- **Base 层**：标准水平高度挥砍（如 `attaxelightcombo01blend`）
- **`#Additive Blend` 层（`_up`）**：高处目标/上坡仰角叠加姿态
- **`#Additive Blend_1` 层（`_down`）**：低矮敌人（如爬虫/倒地敌人）/下坡俯角叠加姿态

> **架构启示**：新战神极少让挥砍在斜坡或面对矮小敌人时“挥空”，核心秘密就是**每一招都预烘焙了 Up/Down Additive Pitch 通道**，运行时按目标高度角或地面坡度直接写入权重！

### 2.3 上半身 Feather 叠层（Upper-Body Layered Replace）
针对“不能打断腿部移动或防御”的高频交互动作，GoW 2018 大量使用带 `Fet / Feather / Replace` 后缀的上半身遮罩混合层：
- **召唤与接斧**：`GlobalRecallReplaceEnter`（1.00s）→ `GlobalRecallReplace`（等待循环）→ `GlobalRecallReplaceCatch`（1.00s）或举盾接斧变体 `GlobalRecallReplaceCatchBlock`（1.00s）；
- **瞄准与轻投掷**：`navCombatAxeAimEnter/Loop/Exit` + `attAxeTossLightCombo01FeatherFull`（1.53s，投斧全程腿部可继续 `AimWalk`）；
- **举盾与受击微晃**：`DefBlockEnter03` + `DefBlockIdleREP03` + `defBlockFlinch`（`defblockreactfeather` 0.83s）+ `csDefBlockParryFeather01`（0.87s）；
- **移动中收斧**：`navAxeSheath02Fet`（3.33s）。

### 2.4 细节微叠层（Hand Pose / Breathing / Hit Twitch）
- `LeftHandPoseBlend`（8 片段，含 `handleftfist` 等 1 帧单帧姿态）与 `RightHandPoseBlend`（8 片段）：按当前握持武器/空手状态实时覆写手指握姿。
- `BreathingBlend`（5 片段）与 `FacePoseBlend`（13 片段）：呼吸胸腔起伏叠加，保持越肩特写镜头下的角色生命力。
- `hitTwitchLeftFet` / `hitTwitchRightFet`：霸体态受击时仅播放上半身微颤叠加，不打断主体出招。

### 2.5 骨骼挂点与双骨架同步（Sockets & Sync）
从 WAD 容器名与 Lua 脚本实测提取的主角关键骨骼挂点与 UE 5.9 标准人形骨架（UE5 Manny/Quinn / MetaHuman）对照如下：

| 逻辑挂点用途 | GoW 2018 原生骨骼名 `[WAD/Lua 实测]` | UE 5.9 推荐 Socket 名称 | 驱动方式与同步时机 |
| --- | --- | --- | --- |
| 利维坦之斧握持点 | `JORightMiddleC1Tip` / `JORightLowerArm2` | `Socket_Axe_HandR` (`hand_r`) | 常规手持/近战/接斧目标点（`M10` `#062` 吸附） |
| 利维坦之斧背负挂点 | `JOBack3` | `Socket_Axe_Back` (`spine_03`) | 收斧入背（`navSheathAxeToBare`）与空手态挂点 |
| 守护者之盾臂甲挂点 | `JOLeftLowerArm2`（FX: `JOTopHolder4/6`） | `Socket_Shield_ArmL` (`lowerarm_l`) | `LuaHook_ShieldON/OFF` 同步展开/折叠 `SK_GuardianShield` |
| 越肩镜头主锚点 | `CamTarg_HeroNeck` / `JOHead1` | `Socket_CamAnchor_Neck` (`neck_01`) | `GameplayCameras` Boom 追踪锚点（消除脚步 Z 轴剧烈抖动） |
| 斧柄左手辅助 IK 点 | `JOLeftLowerArm1` | `Socket_Axe_GripL`（武器骨架上） | 双手重击（`M04/M05/M07/M12`）期间驱动左手 Two-Bone IK |

---

## 3. UE 5.9 UAF + Motion Matching 复刻架构映射图

```mermaid
flowchart TB
    subgraph Inputs["运行时输入与状态源"]
        Mover["UE 5.9 Mover Component\n(Velocity / Acceleration / Trajectory / GroundSlope)"]
        GAS["GAS Ability & Tags\n(WeaponState / Blocking / Aiming / Hitstop)"]
        Target["Soft-Lock Target Info\n(Distance / TargetPitchAngle / WarpTransform)"]
    end

    subgraph UAF["UE 5.9 UAF (Unreal Animation Framework) Evaluation Graph"]
        direction TB
        L1["Layer 1: Full-Body Locomotion\nPose Search / Motion Matching\n(Walk/Jog/Run/Sprint/AimWalk/Starts/Stops/Pivot)\nChooser Table 按 WeaponState × Stance 分流数据库"]
        L2["Layer 2: Action & Combat Slot\nMontage / UAF Sequence Player\n(20 Core Moves + Motion Warping Root Sync)"]
        L3["Layer 3: Upper-Body Layered Blend (Feather)\n(Spine_01+ Mask: Aim / LightThrow / Recall / Block / Sheath)"]
        L4["Layer 4: Combat Pitch & Hit-Reaction Additive\n(Additive Up/Down Aim-Pitch + HitTwitch + Breathing)"]
        L5["Layer 5: Control Rig & Post-Process\n(Foot IK / Slope Warping / Left-Hand Axe Grip IK / HandPose)"]

        L1 --> L2 --> L3 --> L4 --> L5
    end

    subgraph Sync["武器与镜头同步总线"]
        Wep["Weapon Component\n(Axe Socket↔Projectile Spline / Shield Unfold Anim)"]
        Cam["GameplayCameras Director\n(Nav / Combat / Aim / FrostSlam / Cleave)"]
    end

    Mover --> L1
    GAS --> L1 & L2 & L3 & Wep & Cam
    Target --> L2 & L4
    L2 --> Wep
    L5 --> FinalPose["Final Skeletal Mesh Pose"]
```

---

## 4. UE 5.9 分层落地清单（供 E-01-T3 / T4 / T5 接力执行）

| 层级 | UE 5.9 核心模块 | 对应 GoW 2018 机制 | 落地关键参数与验收要点 |
| --- | --- | --- | --- |
| **1. 基础移动层** | **UAF + Pose Search (Motion Matching)** + `ChooserTable` | `Axe_Walk_Start` / `Run_Start` / `Movement` / `Stop` / `BrutalRun` / `AimWalk` | 用 `CharacterTrajectoryComponent`（对接 Mover 预测轨迹）驱动单一 Pose Search 节点；通过 Chooser 按 `WeaponState (Axe / Bare)` × `LocomotionMode (Free / Strafe / Aim / Block / Sprint)` 切换 Pose Search Database，彻底替代 GoW 2018 上百个手工 Tag Blend 节点。 |
| **2. 招式与位移层** | **GAS Ability + Montage/UAF Action Slot + Motion Warping** | `attAxe*` / `attShield*` / `defEvade*` / `motionwarp.lua` | 20 个核心招式全部以 Root Motion 资产进入动作槽；`M01–M07 / M14–M18` 在 Startup 阶段绑定 `UMotionWarpingComponent`（Warp Target 距离上限 `4.5m`、最大旋转角 `120°`），复现贴身磁吸打击感。 |
| **3. 上半身叠层** | **Layered Blend Per Bone (`spine_01` / `clavicle_r` / `clavicle_l`)** | `GlobalRecallReplace*` / `DefBlock*` / `Aim` / `LightThrow Feather` | **双通道独立蒙版**：右臂通道承接 `Recall / Aim / LightThrow`，左臂通道承接 `Shield Block / BlockReact`，确保“举盾移动同时召回接斧（`GlobalRecallReplaceCatchBlock`）”无冲突叠播。 |
| **4. 俯仰与微反应叠加** | **Mesh-Space Additive Blend** | `#Additive Blend (_up/_down)` + `hitTwitch*` + `BreathingBlend` | 将目标高度角 `PitchDelta`（`-30° ~ +30°`）映射为 AimOffset / Additive Up-Down 权重，保证上下坡与矮小敌人挥砍命中点贴合视觉轨迹；霸体受击触发 `0.25s` 上半身 HitTwitch。 |
| **5. 武器与程序化修正** | **Control Rig + Weapon AnimInstance** | `ANM_axe00` / `ANM_kratosshield00` / `Left/RightHandPoseBlend` | Control Rig 负责地面 Foot IK、斜坡骨盆补偿、双手握斧左手 Grip IK 以及奔跑弯道脊柱倾身（复现 `brutalrun60l/60r`）；盾牌与斧头作为带独立骨骼/材质参数的 Actor，接收 `ANS_GoW_WeaponSocketSync` 通知完成展开、充霜与脱手样条飞行。 |
| **6. 顿帧与镜头联动** | **CustomTimeDilation + Unscaled CameraShake** | Hitstop + `shakelibrary.lua` + `camera_frostslam.lua` | 命中时仅对攻击者与受击者应用 `TimeDilation = 0.02`（持续 `03_Combat_FrameData.csv` 对应 `Hitstop_ms`），同步向 `GameplayCameras` 推送 `CameraRig` 与 Unscaled 震动事件。 |
