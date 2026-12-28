# 新战神（GoW 2018）移动、操纵手感与 3C 输入规则规格（02_Locomotion_Control_Spec）

> **文档定位**：GGJ2027 母单 `E-01`（新战神 3C 与利维坦之斧战斗切片）Character & Control（移动与操纵）核心规格。  
> **证据来源**：T1 解包数据 `Saved/Reference/GoW/animations.json`（`ANM_heroa00` 移动混合树、起停转身与闪避片段时长）、`lua_states.json`（`navbranchlogic.lua`、`heroa00/main.lua`、`camera_180attack.lua`）、`dcb.json`，以及 24 fps 技能抽帧图集。

---

## 1. 操纵模型核心特征：厚重真实感 × 战斗零迟滞响应

新战神 2018 的 Character & Control 在“写实物理惯性（Weight & Groundedness）”与“硬核动作响应性（Responsive Combat Control）”之间采用了**双模态操纵切换**：

1. **探索自由朝向 vs 战斗/瞄准锁定朝向（Strafe Front-Bias）**：
   - 正常探索时（Walk / Jog / Sprint），奎托斯支持 360° 摇杆相对镜头移动，但起跑、急停与大角度折返均带有明确的**重心下沉与踏步转身（Plant Turn）**——来自 `navbranchlogic.lua` 的 `LuaHook_StartBranches`、`LuaHook_PlantTurnBranches`、`LuaHook_NavStop`。
   - 一旦进入**战斗态（Combat）**、**举盾态（Blocking）**或**瞄准态（Aiming）**，角色立即切换为**面向镜头前方的八向/六向平移（CharacterStrafeFrontBias）**：在 `ANM_heroa00` 中，这一设计直接体现为 `Movement#CharacterStrafeFrontBias Tag Blend`、`Axe_Walk_Start#CharacterStrafeGamepadFrontBias Blend` 和 `AimWalk` 四向平移动画组。
2. **攻击磁性吸附（Combat Magnetism / Soft Lock-On）**：
   - 无硬锁定时，每次 R1/R2 输入均会在 **3.5m–5.5m 扇形锥内**自动选取最贴近左摇杆（无摇杆输入时取镜头前向）的敌方目标，通过 Root Motion Warping（对应 `r_perm.wad` 中 `libraries/creature/motionwarp.lua`）将奎托斯在 Startup 阶段平滑旋转并滑步贴近目标至最佳挥击距离。
   - **防御性取消高于一切**：举盾（L1）与闪避（X）拥有最高打断优先级，可在绝大多数常规招式的 Recovery 甚至 Active 末段即时取消，消除写实动画带来的操作拖沓感。

---

## 2. 步态分级、速度曲线与动画片段实测锚点

下表结合 `animations.json` 中 `ANM_heroa00` 解包片段周期与 UE 5.9 `Mover` 复刻目标参数给出完整步态定义：

| 步态（Gait） | 输入条件 | GoW 2018 原生动画组 / 片段 `[ANM 实测]` | 原生循环/片段时长 `[ANM 实测]` | 目标移动速度 (cm/s) `[UE复刻目标]` | 加速度 / 制动减速度 (cm/s²) | 转向速率 (°/s) | 越肩相机联动 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **静止待机（Idle）** | 左摇杆 < 0.15 | `navCombatIdle_right` (6.667s) / `navCombatIdle_left_trans_right` (3.000s) | `6.667 s` (200f@30) | `0` | — | 原地转身阈值 `>45°` (`LuaHook_IdleTurn`) | `PLYR_Nav_Base_Idle` + `SlopIdle` |
| **瞄准缓步（Aim Walk）** | L2 按住 + 移动 | `AimWalk` (`combatwalkf/b/l/r_1`) | `2.533 s` (76f@30) | **`145–170`** | Acc `900` / Dec `1400` | 强制对齐镜头 Yaw (`720°/s`) | `AIM_Default` (`1.5m`) |
| **举盾缓步（Block Walk）** | L1 按住 + 移动 | `DefBlockIdleREP03` (6.667s) 上半身叠加 + 下半身 Walk | — | **`160–185`** | Acc `950` / Dec `1500` | 强制对齐镜头 Yaw (`540°/s`) | `BoomDamping` 增强 |
| **步行（Walk）** | 摇杆推量 `0.15–0.45` | `Movement#Walk Forward/Backward` (`navaxewalkf/lf/rf/b/lb/rb`) | `2.233 s` (67f@30) | **`180–210`** | Acc `850` / Dec `1200` | `360°/s` | `PLYR_Nav_Base_Idle/Jog` 过渡 |
| **战斗慢跑（Jog / Combat Run）** | 摇杆推量 `0.45–1.00` | `Movement#Jog Forward/Backward` (`navaxejogf/lf/rf/b/lb/rb`) | `1.467 s` 前 / `1.500 s` 后 (44–45f@30) | **`420–460`**（后退 `340`） | Acc `1400` / Dec `1800` | 探索 `480°/s` / 战斗平移朝前 | `PLYR_Nav_Base_Jog` / `CBT_Nav_Near` |
| **全速跑（Run）** | 探索满推摇杆 | `Movement#Run Forward/Backward` (`navaxerunf/lf/rf/b/lb/rb`) | `1.467 s` 前 / `1.500 s` 后 (44–45f@30) | **`520–560`** | Acc `1600` / Dec `2000` | `420°/s`（带 `60L/60R` 倾斜） | `PLYR_Nav_Wide_22mm_Jog` |
| **斯巴达疾跑（Spartan Sprint）** | 移动中按下 L3 | `BrutalRunStart` (2.133s) → `BrutalRunF` (`brutalrun/60l/60r`) → `BrutalRunStop` (2.000s) | 循环 `1.167 s` (35f@30) | **`680–720`** | Acc `1900` / Dec `2200` | `260°/s`（大弯道倾身，禁止原地锐折） | FOV +5° + `FSE_SWAY_RUN_SPRINT`；支持 L3+R1/R2 疾跑攻击 |

> **关键发现（起停与急转分支）**：`ANM_heroa00` 中存在完整的 `Axe_Walk_Start`（24 片段）与 `Axe_Run_Start`（24 片段），按 `DampingPadDirection` × `CameraFacingDelta`（`0° / ±90° / ±180°`）× `CharacterStrafeGamepadFrontBias` 分支；急停则包含左/右落脚点区分（`navaxerunfstoplfoot` 2.267s、`navaxewalkfstoprfoot` 3.333s）与转身急停（`navWalkStopTurn90L/R`、`navWalkStopTurn120L/R`）。在 UE 5.9 中无需手工拼接 50+ 状态机节点，可直接映射为 **UAF + Pose Search / Motion Matching** 的 Trajectory + Facing 通道！

---

## 3. 核心机动动作操纵规格

### 3.1 闪避两段式（Step Evade → 6-Way Dodge Roll）
新战神的闪避不是单一翻滚，而是标志性的 **“轻按滑步 → 双击翻滚”两段链式结构**：
- **第 1 段：滑步闪避（Step Evade）**
  - **输入**：单按 `X`（键盘 `Space`）+ 左摇杆方向（无输入默认向后滑步）。
  - **原生片段**：`defEvadeRunStart`（8 向混合：`fl/fr/bl/br/lf/lb/rf/rb`，完整片段 `0.9667s` = 29f@30fps / 58f@60fps）。
  - **有效位移与无敌帧（抽帧 `axe_tier01_axeevadeattack_light` `#022–#028` 与 `back` `#041–#046` 实测）**：核心爆发滑步持续 **6f @24fps（250ms / 15f @60fps）**，位移约 `2.0–2.4 m`；无敌帧（i-frames）覆盖 `2f–14f @60fps`（约 `200ms`），其中前 `100ms`（`2f–8f @60fps`）为 **精准闪避判定窗（Just-Evade）**，对应 DCB 中的 `LuaHook_Perk_Defense_OnJustEvade_*`。
  - **派生窗口**：滑步启动后 `150ms–320ms`（`9f–19f @60fps`）内：
    - 再次按下 `X` → 无缝衔接第 2 段 **六向翻滚（Dodge Roll）**；
    - 按下 `R1` → 触发 **前/后闪避反击（Evade Attack：`attEvadeAxeLight01` / `attAxeSpecialEvadeTossShort`）**；
    - 按下 `L1` / 推摇杆 → 约 `250–280ms` 后可迅速格挡或恢复移动。
- **第 2 段：六向翻滚（6-Way Dodge Roll）**
  - **输入**：在 Step Evade 链式窗口内二次按下 `X`。
  - **原生片段**：`defDodgeRollSixWayNEW`（6 向：`fl/fr/l/r/bl/br`，完整片段 `1.1333s` = 34f@30fps / 68f@60fps）。
  - **有效位移与无敌帧**：位移约 `3.4–3.8 m`，无敌帧约 `3f–21f @60fps`（`300ms`），但收招硬直显著长于滑步（约 `42f @60fps` 才可再次取消），形成清晰的高收益/高风险博弈。
- **防卡墙检查**：对应 DCB 钩子 `LuaHook_Evade_CollisionCheck`（17 次引用）与 `LuaHook_BackEvadeDistanceCheck`，UE 复刻中由 `Mover` 胶囊体 Sweep 配合 `SlideAlongSurface` 保证贴墙滑步不穿模、不卡死。

### 3.2 180° 快速转身（Quick Turn 180°）
- **输入**：方向键 `↓` 或 `L3 + ↓`（键盘 `Q` 或 `X`）；对应 `camera_180attack.lua` 中检测的 `DownDown` / `L3Down`。
- **原生片段**：`navCombatTurn180L` / `navCombatTurn180R`（各 `0.9000s` = 27f@30fps / 54f@60fps）。
- **相机与取消协同**：在 `0.28–0.35s` 内同步完成角色 Root 180° 旋转与越肩相机 180° 甩镜（`OrbitConstraint.RotationMax = 360°`），`0.30s`（18f@60fps）起即可直接取消接 `R1`（`LuaHook_AxeLightTurn180` 回身横斩）、举盾 `L1` 或滑步 `X`。

### 3.3 武器拔收与空手切换（Weapon Draw / Sheath & Bare-Handed Swap）
- **输入**：方向键 `→`（键盘 `1`）收起/拔出利维坦之斧；**投出斧头后自动进入空手+盾牌姿态**；任意时刻按 `△`（键盘 `R` / 鼠标右键辅助）召唤利维坦之斧回手。
- **原生片段**：`navSheathAxeToBare`（`1.0667s` = 32f@30fps）、`navSheathBareToAxe`（`0.8333s` = 25f@30fps）、战斗快切 `navCombatSheathAxeToBare` / `navCombatSheathBareToAxe`（含收招尾帧 `2.000s`，实际挂点切换点在 `~0.35–0.45s`）；移动中收斧走上半身 Feather 混合 `navAxeSheath02Fet`。
- **双武器状态机耦合**：空手态并非弱化态，而是具备**更快起手（12f@60fps vs 斧 17f@60fps）**与**极高眩晕槽（Stun）积累**的战术姿态，配合盾牌自动展开（`LuaHook_ShieldON/OFF`）构成“投斧控场 → 空手打晕 → 召唤回手斩（Returning Whirlwind）”的标志性循环。

---

## 4. 输入缓冲、按键映射与取消优先级矩阵

### 4.1 输入缓冲（Input Buffering）与触发规则

| 机制 | 推荐窗口 `[UE复刻目标]` | 设计说明 |
| --- | --- | --- |
| **攻击连段输入缓冲（Attack Buffer）** | **`200 ms`（12f @60fps）** | 在当前招式进入 CancelWindow 前 200ms 按下的 R1/R2 会暂存并在窗口开启首帧消费；仅保留最后一次输入（Last-Input-Wins）。 |
| **防御/闪避高优缓冲（Defense Buffer）** | **`150 ms`（9f @60fps）** | 略短于攻击缓冲，防止玩家误按残留导致迟滞翻滚，同时确保受击硬直/收招边缘即时响应。 |
| **切架势停顿窗（Switch Stance Pause）** | **`550–750 ms`（33–45f @60fps）** | 在任一斧/空手轻击收招后**不输入方向与攻击**，停顿约 0.6s 触发武器微光与握姿切换（`navAxeDelayStanceEnter01`），随后按 R1/R2 派生高倍率延迟架势技（如 `M06` 回旋扫）。 |
| **精准弹反窗（Perfect Parry Window）** | **`180–200 ms`（11–12f @60fps）** | 按下 L1 起前 180–200ms 受到可格挡攻击触发弹反（金色冲击波 + 625ms 慢动作反击窗）；超过该窗口则转为普通格挡。 |
| **双击判定窗（Double-Tap Window）** | **`250 ms`（15f @60fps）** | 适用于 `X → X`（滑步接翻滚）与 `L1 → L1`（盾击破防 `Shield_BlockBreak`）。 |
| **长按蓄力阈值（Hold Threshold）** | **`220 ms`（13f @60fps）** | 区分点按 R2（常规重击）与长按 R2（处刑者顺劈 / 空手蓄力盾击 / 蓄力重投）。 |

### 4.2 手柄（DualSense / XInput）与键鼠默认映射

| 动作 | 手柄输入（GoW 2018 默认） | 键鼠映射（PC 默认） | GAS InputTag |
| --- | --- | --- | --- |
| 移动 / 视角 | Left Stick / Right Stick | WASD / Mouse XY | `Input.Move` / `Input.Look` |
| 轻攻击（Light） | `R1` | `LMB`（鼠标左键） | `Input.Combat.LightAttack` |
| 重攻击（Heavy / Hold） | `R2` / Hold `R2` | `RMB`（非瞄准态）或 `Shift+LMB` / 侧键 | `Input.Combat.HeavyAttack` |
| 举盾格挡 / 弹反 / 双击破防 | `L1` / Tap `L1` / Double `L1` | `Q` 或 `F`（可配 `Shift`） | `Input.Combat.Block` |
| 越肩瞄准（Aim） | Hold `L2` | Hold `RMB` | `Input.Combat.Aim` |
| 召唤利维坦之斧回手（Recall） | `△`（Triangle） | `R` / `E` | `Input.Combat.AxeRecall` |
| 闪避（滑步 / 双击翻滚） | `X` / Double `X` | `Space` / Double `Space` | `Input.Movement.Evade` |
| 疾跑（Spartan Sprint） | `L3` | `Left Shift` | `Input.Movement.Sprint` |
| 180° 快速转身 | `D-Pad Down` / `L3+Down` | `X` | `Input.Movement.QuickTurn180` |
| 武器拔收 / 空手切换 | `D-Pad Right` | `1` | `Input.Combat.ToggleWeapon` |
| 轻 / 重冰霜符文（Runic） | `L1 + R1` / `L1 + R2` | `Block + LMB` / `Block + RMB` | `Input.Combat.RunicLight` / `RunicHeavy` |

### 4.3 动作取消优先级层级（从高到低）

```
[P0 最高] 受击硬直/击飞（HitReact, 非霸体态）
    ↓
[P1 极高] 完美弹反 & 常规举盾（Block/Parry） / 滑步闪避（Step Evade）
          └─ 除不可取消的强承诺窗口（处刑者顺劈嵌斧期、重符文跃空期、翻滚中段）外，
             均可在 Startup 极早期（≤4f）或 Active 末帧起即时取消攻击！
    ↓
[P2 高]   符文技（Runic L1+R1/R2） / 越肩瞄准（Aim L2） / 斧头召唤（Recall △，上半身叠层不打断移动）
    ↓
[P3 中]   常规攻击连段派生（R1→R1→R1→R1 / R1×n→R2 / Switch Stance / Evade Attack / Parry Counter）
    ↓
[P4 低]   常规移动取消（Locomotion Cancel，仅在 Recovery 末段或 CancelWindow 开放后生效）
```

---

## 5. UE 5.9 Mover + Enhanced Input 落地要点（供 E-01-T3 直接落地）

1. **Mover 移动状态机（`UMoverComponent`）**：
   - 使用 `WalkingMode` 作为基础地面移动模式，自定义 `FGoWLayeredMove_StepEvade`、`FGoWLayeredMove_DodgeRoll`、`FGoWLayeredMove_AttackWarp` 三个 `FLayeredMoveBase` 驱动 Root Motion 位移与战斗吸附（保证网络/回放确定性与碰撞贴墙滑动）。
   - 通过 `FCharacterDefaultInputs` 传入 `OrientationIntent`：探索态使用 `MoveInput` 方向，战斗/举盾/瞄准态切换为 `CameraForward` 驱动八向平移（Strafe Front-Bias）。
2. **Enhanced Input Triggers**：
   - `IA_Evade` 绑定 `Tap`（单按滑步）与 `Combo/DoubleTap(0.25s)` 状态判定；
   - `IA_HeavyAttack` 使用 `Tap` vs `Hold(0.22s)` 触发器区分常规 R2 与处刑者顺劈 / 空手蓄力盾击；
   - `IA_RunicLight` / `IA_RunicHeavy` 使用 `ChordedAction(IA_Block)` 映射 `L1+R1` 与 `L1+R2`，并设置高消费优先级屏蔽单独 R1/R2。
3. **GAS 标签驱动状态隔离**：
   - 统一以 `State.Weapon.AxeInHand`、`State.Weapon.AxeThrown`、`State.Weapon.AxeHolstered`、`State.Combat.Blocking`、`State.Combat.Aiming`、`State.Action.Evading`、`State.Action.SuperArmor` 控制所有能力激活条件与相互打断（`CancelAbilitiesWithTag` / `BlockAbilitiesWithTag`）。
