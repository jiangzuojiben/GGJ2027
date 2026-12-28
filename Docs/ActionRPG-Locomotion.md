# E-01-T6 越肩移动联调

在 `/Game/ActionRPG/Maps/L_ActionRPG_Arena` 启动 PIE。WASD 或左摇杆控制移动，右键瞄准，Q 举盾，1 切换持斧与空手，X 转身，空格垫步。垫步后 150–320 ms 内再按空格接翻滚，提前按下的第二次输入会等到窗口开启。无方向时默认向镜头后方闪避。

## 运行时

- `AActionRPGPawn` 通过 Walking 的方向和速度输入驱动胶囊。自由探索朝移动方向转身，战斗、瞄准、举盾和软锁定时朝向镜头。角色位置以 Mover 碰撞结果为准。
- `ActionLocomotion.cpp` 在运行时创建 UAF 动画树。MoverAnimNext 输出轨迹，Pose History 收集双脚，Motion Matching 搜索 `PSD_Ground`。Strafe Warping 校正方向，`UActionGroundRig` 执行上下身修正。UE 5.9 的部分节点只有插件私有头文件，升级引擎时需核对反射字段。
- `CHT_Stance` 以 GameplayTag 选择三个姿态配置。三个配置共享一个下半身数据库。姿态切换插值手腕目标，避免重启动画树。投斧逻辑可设置 `State.Weapon.AxeThrown`，主动收放可调用 `SetAxeInHand`。盾牌优先，松开后恢复当前武器状态。

## T3 资产交接

当前 `/Game/ActionRPG/Locomotion` 使用引擎 TutorialTPP 与八条程序生成的训练片段。训练道具只用于区分姿态。正式资源要求与 T3 的 SK_Hero、SM_Axe、SK_Shield、AxeSocket、ShieldSocket 路径及命名一致，骨架按 Y 前向、Z 向上、厘米单位及 UE 人形骨名处理。实际骨名、模型轴向、手腕目标和脚底高度须复核。

T3 导入并通过检查后，在无 PIE、无未保存包的本工程编辑器控制台运行一次 `ActionRPG.CreateLocomotion`。该命令仅创建新包，从 T3 的 `Animations/Locomotion` 读取同骨架且启用根运动的序列，输出到 `/Game/ActionRPG/Locomotion/Imported`。目录已有同名资源时停止，不能覆盖重建。重新打开工程后，Pawn 会在 SK_Hero 和 Imported/CHT_Stance 都存在时使用正式资源。检查数据库的八向覆盖、起停和折返样本，并在实际骨架上复测滑步、穿插、手握及坡面接地。
