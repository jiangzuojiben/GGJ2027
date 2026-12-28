# 新战神（GoW 2018）精选 20 核心招式逐帧 Frame Data 精标手册（03_Combat_FrameData）

> **文档定位**：GGJ2027 母单 `E-01` 战斗数值与帧窗口单一事实源（SSOT），与同目录机读数据表 [03_Combat_FrameData.csv](./03_Combat_FrameData.csv) 严格一一对应。  
> **标注覆盖**：20 个核心招式横跨 **利维坦之斧近战（7 招）**、**投掷/召回/符文（5 招）**、**守护者之盾防御与弹反（4 招）**、**空手+盾牌（2 招）**、**越肩 3C 机动（2 招）**。

---

## 1. 逐帧标注方法论与帧率换算口径

1. **双源交叉校验**：
   - **视觉逐帧源（M01–M19）**：全部基于 T1 无损解包的 Bink2 技能演示原帧 `Saved/Reference/GoW/frames/<video>/%06d.jpg`（原生 **24 fps**，单帧精度 `41.67 ms`），逐帧拼图核验起手帧、命中火花/冰爆帧、顿帧静止帧数、取消派生帧与收招回正帧。
   - **二进制动画与脚本源（M01–M20）**：交叉核对 `Saved/Reference/GoW/animations.json`（`ANM_heroa00` 原生 **30 fps** 片段总时长）、`camera.json`（Lua 镜头字面量）与 `lua_states.json`（DCB 钩子）。注：`M20_3C_QuickTurn180` 在技能演示视频集中无独立视频，标注严格以解包片段 `navCombatTurn180L/R`（`0.9000 s`）+ `camera_180attack.lua` 为据，并在 `Evidence_Type` 明确区分。
2. **统一帧率换算规则（UE 5.9 目标 60 fps 模拟帧）**：
   - `毫秒 (ms) = 24fps 实测帧数 × (1000 / 24) ≈ 24f × 41.667 ms`
   - `60fps 帧数 (60f) = round(24fps 实测帧数 × 2.5)`（如 `7f @24fps → 292 ms → 17f @60fps`）
   - **字段口径定义**：
     - **Startup（起手前摇）**：输入消费首帧至 Active 判定开启前 1 帧。
     - **Active（有效判定窗）**：武器 Hitbox / 投射物飞行 / 无敌帧 / 180° 甩镜旋转生效区间（持续格挡 `M13` 记 `0` 表示 Hold 态持续）。
     - **Hitstop（命中顿帧）**：命中接触瞬间攻击者与受击者时间膨胀/冻结帧数（仅作用于角色骨架与位移，**不冻结相机震动**）。
     - **CancelWindow Start（取消窗起点）**：从招式第 0 帧起算，最早可被下一段连招/闪避/格挡合法打断的帧号（60 fps）。
     - **Recovery（实战收招硬直）**：Active 结束至恢复自由待机/全动作可取消的帧数（注：原生 ANM 片段总长往往包含长达 1.5–2.5s 的自然收势 Idle 尾巴，实战可操作总帧数 `Total_Actionable_60f` 显著短于 `Clip_Duration_Sec`）。

---

## 2. 20 个核心招式总览表（60 fps / ms 基准）

| ID | 分类 | 招式名称 | 输入 | Startup (60f / ms) | Active (60f / ms) | Hitstop (60f / ms) | Cancel窗起 (60f / ms) | Recovery (60f / ms) | 原生 ANM 片段 (总长) | 抽帧视频证据 (24fps) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **M01** | 斧近战 | 利维坦之斧 轻击第1段 | `R1` | `17f` / 292ms | `8f` / 125ms | `5f` / 83ms | `30f` / 500ms | `32f` / 533ms | `attAxeLightCombo01Blend` (3.00s) | `axe_tier01_melee_node01` `#036-#049` |
| **M02** | 斧近战 | 利维坦之斧 轻击第2段 | `R1→R1` | `20f` / 333ms | `10f` / 167ms | `5f` / 83ms | `38f` / 625ms | `33f` / 542ms | `attAxeLightCombo02Blend` (1.80s) | `axe_tier01_melee_node01` `#049-#065` |
| **M03** | 斧近战 | 利维坦之斧 轻击第3段 | `R1×3` | `22f` / 375ms | `12f` / 208ms | `7f` / 125ms | `45f` / 750ms | `38f` / 625ms | `attAxeLightCombo03Blend` (2.00s) | `axe_tier01_melee_node01` `#066-#089` |
| **M04** | 斧近战 | 利维坦之斧 轻击第4段寒霜终结 | `R1×4` | `35f` / 583ms | `15f` / 250ms | `10f` / 167ms | `68f` / 1125ms | `40f` / 667ms | `attAxeLightCombo04Blend` (3.50s) | `axe_tier01_melee_node01` `#090-#126` |
| **M05** | 斧近战 | 利维坦之斧 处刑者顺劈 | `Hold R2` | `80f` / 1333ms | `18f` / 292ms | `25f` / 417ms | `135f` / 2250ms | `52f` / 867ms | `attAxeHeavy20` / `csHaymakerAxeCleave` (2.43s) | `axe_tier01_melee_node01_subnode01` `#034-#102` |
| **M06** | 斧近战 | 利维坦之斧 切架势回旋扫 | `R1→停顿→R1` | `25f` / 417ms | `50f` / 833ms | `5f` / 83ms | `90f` / 1500ms | `30f` / 500ms | `attAxeLightComboPauseBlend` / `DelayLight01` (2.77s) | `axe_tier02_melee_node01` `#055-#107` |
| **M07** | 斧近战 | 利维坦之斧 疾跑跃击寒霜砸地 | `L3+R2` | `40f` / 667ms | `18f` / 292ms | `10f` / 167ms | `73f` / 1208ms | `30f` / 500ms | `attAxeHeavySprintL01` (3.27s) | `axe_tier01_melee_node01_subnode04` `#037-#072` |
| **M08** | 斧远程 | 利维坦之斧 越肩瞄准轻投掷 | `L2+R1` | `15f` / 250ms | `22f` / 375ms | `0f` / 0ms | `30f` / 500ms | `15f` / 250ms | `attAxeTossLightCombo01FeatherFull` (1.53s) | `axe_tier01_throw_node01_subnode03` `#016-#048` |
| **M09** | 斧远程 | 利维坦之斧 越肩瞄准重投掷 | `L2+R2` | `28f` / 458ms | `20f` / 333ms | `0f` / 0ms | `58f` / 958ms | `32f` / 533ms | `axeTossVerticalEnter` / `OverheadRight` (2.23s) | `axe_tier01_throw_node01_subnode02` `#014-#059` |
| **M10** | 斧远程 | 利维坦之斧 召唤回手接斧 | `△` | `22f` / 375ms | `15f` / 250ms | `8f` / 125ms | `30f` / 500ms | `12f` / 200ms | `GlobalRecallReplaceEnter/Catch` (1.00s) | `axe_tier01_throw_node01_subnode03` `#053-#068` |
| **M11** | 斧远程 | 利维坦之斧 归来旋风斩 | `空手△→R1` | `30f` / 500ms | `38f` / 625ms | `5f` / 83ms | `98f` / 1625ms | `28f` / 467ms | `attAxeLightCombo03Recall` (3.00s) | `axe_tier01_throw_node01_subnode04` `#038-#081` |
| **M12** | 斧符文 | 冰霜重符文·寒霜跃砸 | `L1+R2` | `75f` / 1250ms | `30f` / 500ms | `10f` / 167ms | `145f` / 2417ms | `48f` / 800ms | `attAxeHeavyFrostSpecialSlam` (3.70s) | `frostspecialaxeleap` `#050-#116` |
| **M13** | 盾防御 | 守护者之盾 举盾格挡与受击 | `Hold L1` | `4f` / 67ms | `Hold` | `5f` / 83ms | `10f` / 167ms | `25f` / 417ms | `DefBlockEnter03` (0.67s) / `defBlockReactLightF` | `frostspecialaxeleap` `#018-#022` & `blockbreak` `#032-#042` |
| **M14** | 盾防御 | 守护者之盾 双击盾击破防 | `L1×2` | `25f` / 417ms | `10f` / 167ms | `5f` / 83ms | `55f` / 917ms | `35f` / 583ms | `attShieldBlockBreaker` (2.00s) | `axe_tier01_blockbreak` `#062-#092` |
| **M15** | 盾弹反 | 守护者之盾 精准弹反→轻反击 | `L1弹反→R1` | `15f` / 250ms | `20f` / 333ms | `8f` / 125ms | `58f` / 958ms | `37f` / 617ms | `csDefBlockParry01` / `attShieldParryLight01` (2.57s) | `axe_tier01_parryattack_light` `#024-#074` |
| **M16** | 盾弹反 | 守护者之盾 精准弹反→重反击 | `L1弹反→R2` | `38f` / 625ms | `25f` / 417ms | `10f` / 167ms | `85f` / 1417ms | `30f` / 500ms | `attShieldParryHeavy01` (4.17s) | `axe_tier01_parryattack_heavy` `#031-#089` |
| **M17** | 空手盾 | 空手+盾牌 轻击四连段 (Hit1基准) | `空手R1×4` | `12f` / 208ms | `8f` / 125ms | `5f` / 83ms | `22f` / 375ms | `28f` / 467ms | `attShieldComboLightL01~L04a` (1.60–2.87s) | `axe_tier01_bare_node01` `#034-#086` |
| **M18** | 空手盾 | 空手+盾牌 蓄力盾猛重击 | `空手Hold R2` | `35f` / 583ms | `15f` / 250ms | `8f` / 125ms | `140f` / 2333ms | `25f` / 417ms | `attShieldGong01` / `attBareShoulderHeavy` (3.67s) | `axe_tier01_bareheavyhold_upgrade` `#034-#098` |
| **M19** | 3C机动 | 滑步闪避 / 六向翻滚与闪避斩 | `X` / `XX` / `X+R1` | `2f` / 33ms | `15f` / 250ms | `0f` / 0ms | `12f` / 200ms | `13f` / 217ms | `defEvadeRunStart` (0.97s) / `defDodgeRollSixWayNEW` | `axe_tier01_axeevadeattack_light` `#022-#060` |
| **M20** | 3C机动 | 越肩 3C 180° 快速转身 | `↓` / `L3+↓` | `3f` / 50ms | `18f` / 300ms | `0f` / 0ms | `18f` / 300ms | `33f` / 550ms | `navCombatTurn180L/R` (0.90s) | `[ANM+camera_180attack.lua]` |

---

## 3. 分模块逐帧精标与挂点/镜头/取消细则

### 3.1 利维坦之斧近战组（M01–M07）
- **四段轻击节奏梯度（M01 → M04）**：起手帧呈严格阶梯递增 `17f → 20f → 22f → 35f`，顿帧同步放大 `5f → 5f → 7f → 10f`，形成“前三拍利落连打、第四拍深蹲蓄势+高爆发霜爆砸地”的标志性重兵器韵律。
- **武器挂点规则**：全程锚定右手主握点 `JORightMiddleC1Tip`（UE 映射 `weapon_r`），左手在 `M01/M03/M04/M05/M07` 的高力矩挥砍期通过 Two-Bone IK 辅助握住斧柄下端；`M06`（切架势回旋扫）在 `#075–#095` 脱手沿局部水平椭圆轨迹高速自转，并在 `#097` 精准回到右手。
- **处刑者顺劈（M05）双态分化**：蓄力前 `55f`（`#034–#056`）允许玩家随时用 L1/X 撤销；一旦松手下劈（`#058`）即进入强承诺霸体态；命中普通人形敌人后触发 `25f` 嵌斧顿帧 + 镜头推近至 `1.95m` + 右脚蹬踢拔斧（`csBrawlerAxeCleaveFDmgSpartanKick`），期间赋予无敌帧防止被围殴秒杀。

### 3.2 投掷、召回与冰霜符文组（M08–M12）
- **越肩瞄准与双投掷对比（M08 vs M09）**：
  - `M08` 轻投掷起手仅 `15f`（250ms），水平飞旋、近乎零弹道下坠，主打打断远程敌人与快速触发弱点；
  - `M09` 重投掷起手 `28f`（458ms），过顶竖直重掷，命中后持续嵌入目标躯干造成**硬控冰冻**，此时奎托斯立即切入空手态（M17/M18）处理其余敌人。
- **召唤回手（M10）手感核心**：
  - 上半身完全 Feather 叠层（`GlobalRecallReplaceEnter/Catch/CatchBlock`），**完全不锁脚下移动与举盾**；
  - 斧头飞返采用带外弧偏置的二次/三次贝塞尔样条（偏向角色右侧外抛再向掌心收束），命中沿途敌人触发二次伤害；
  - 接斧瞬间 `#062–#064` 注入 `8f` 掌心顿挫感 + `FSE_SWAY_AXE_SUMMON` 镜头脉冲 + 霜花粒子，构成新战神最具辨识度的触觉反馈。
- **冰霜重符文·寒霜跃砸（M12）**：
  - T1 解包形成完整证据闭环：`frostspecialaxeleap.bk2`（`#050–#116`）+ `r_frostspecialaxeleap.wad`（4 组 FX 动画）+ `r_heroa00.as`（`attAxeHeavyFrostSpecialSlam` 3.700s）+ `camera_frostslam.lua`（实测 `Distance=4.25m, Pitch=-8.0°, TiltUp/Down=8.0°, Duration=2.0s, FSE_SHAKE_FROSTSLAM`）。

### 3.3 守护者之盾防御与弹反组（M13–M16）
- **盾牌展开/折叠挂点同步**：盾牌常驻左前臂 `JOLeftLowerArm2`（UE 映射 `shield_l`），通过 `LuaHook_ShieldON` / `LuaHook_ShieldOFF` 驱动独立骨架资产 `ANM_kratosshield00` 的 `kratosShield00_ON` / `kratosShield00_OFF` 展开机械扇叶，与手部 `DefBlockEnter03` 在 `4f`（67ms）内完成逻辑格挡接管。
- **弹反慢动作反击窗（M15 & M16）**：
  - 逐帧实测（`11_parry_light` `#024–#041`、`12_parry_heavy` `#031–#048`）确认：精准弹反（受击前 `180–200ms` 按 L1）命中后立即触发 **~625–667 ms（15–16f @24fps / 38–40f @60fps）的全局时间膨胀慢动作窗**；
  - 玩家在慢动作窗内按 `R1` 派生 `M15` 轻反击（快起手 `15f`、广角火光击退），按 `R2` 派生 `M16` 重反击（起手 `38f`、熔岩震荡砸地击飞），反击全过程享有霸体与高免伤保护。

### 3.4 空手+盾牌与 3C 机动组（M17–M20）
- **M17 空手四连段子段帧表（`axe_tier01_bare_node01` 实测拆解）**：
  - **Hit 1（右直拳 `attShieldComboLightL01`）**：`#034–#042` → Startup `12f` (208ms) / Active `8f` (125ms) / Hitstop `5f` (83ms) / Cancel `@22f`
  - **Hit 2（左反手摆拳 `attShieldComboLightL02a`）**：`#043–#051` → Startup `12f` (208ms) / Active `8f` (125ms) / Hitstop `5f` (83ms) / Cancel `@22f`
  - **Hit 3（右突进肘/直击 `attShieldComboLightL03a`）**：`#052–#058` → Startup `10f` (167ms) / Active `7f` (125ms) / Hitstop `3f` / 末帧 `#057` 自动展开守护者之盾
  - **Hit 4（盾牌大横扫终结 `attShieldComboLightL04a`）**：`#058–#086` → Startup `8f` (125ms 衔接自 H3) / Active `12f` (208ms) / Hitstop `8f` (125ms) / Cancel `@50f`（对应全段 `#078`）
- **M19 闪避两段与派生子段拆解（`axe_tier01_axeevadeattack_light` & `light_back`）**：
  - **Step Evade（滑步 `defEvadeRunStart`）**：Startup `2f` / 爆发滑步 Active `15f` (250ms, i-frames `f2–f14`, Just-Evade `f2–f8`) / Chain 窗 `f9–f19` / Recovery `13f`；
  - **6-Way Roll（翻滚 `defDodgeRollSixWayNEW`）**：由滑步 Chain 窗再按 `X` 派生，总长 `68f` (1.133s)，i-frames `f3–f21` (300ms)，Cancel `@42f`；
  - **Forward Evade Strike（前闪斩 `attEvadeAxeLight01`）**：由滑步接 `R1`（`#029–#060`），Startup `20f` (333ms) / Active `25f`（两段扫斩 `#037–#048`） / Hitstop `5f` / Cancel `@63f`；
  - **Back Evade Strike（后撤甩斧斩 `attAxeSpecialEvadeTossShort`）**：后滑步 `#041–#046` 接 `R1`，Startup `15f` / 弧形短投扫击 `#050–#068` / 接斧 `#070`。

---

## 4. UE 5.9 GAS + AnimNotifyState 数据驱动落地规范

为确保后续子单（`E-01-T4` / `E-01-T5`）可直接消费本表实现零硬编码战斗切片，建议在 UE 5.9 中按以下结构映射：

1. **数据表结构（`FGoWMoveFrameDataRow : FTableRowBase`）**：直接导入 `03_Combat_FrameData.csv` 的核心列（`MoveID`, `StartupFrames`, `ActiveFrames`, `HitstopFrames`, `CancelStartFrame`, `RecoveryFrames`, `CameraRigTag`, `WeaponSocketState`, `DamageMultiplier`, `StunValue`, `FrostValue`）。
2. **Montage / UAF AnimNotifyState 窗口规范**：
   - `ANS_GoW_HitboxWindow`：精确对应 `[Startup, Startup + Active]`，绑定武器骨骼胶囊体 Sweep（Axe Blade / Shield Face / Fist），命中后通过 `UGameplayEffect` 派发伤害、霜蚀、眩晕与 `Hitstop`（基于 `CustomTimeDilation = 0.02` 持续 `Hitstop_ms`）。
   - `ANS_GoW_CancelWindow`：起点对齐 `CancelWindow_Start_60f`，按允许取消的 Tag 掩码（`Cancel.Combo` / `Cancel.Defense` / `Cancel.Evade` / `Cancel.Move`）分轨配置，供 `UGoWInputBufferComponent` 即时消费缓冲输入。
   - `ANS_GoW_WeaponSocketSync`：驱动 `JORightMiddleC1Tip ↔ JOBack3 ↔ World_Projectile` 切换及 `Shield_ON/OFF` 骨骼展开动画。
   - `ANS_GoW_SuperArmor` / `ANS_GoW_Invulnerable`：精确覆盖 `M04/M05/M07/M12/M15/M16/M18` 霸体段与 `M19` 无敌/精准闪避窗。
