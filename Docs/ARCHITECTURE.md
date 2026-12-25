# 架构说明

本文描述源码基准 `a8f9e8d` 的实现关系，不把原工程的资产配置或尚未验证的运行行为视为源码能力。独立 Release 资源采集自发布工作区，其版本以资源清单为准，不声称全部来自该提交。

## 两个模块

```text
ZeroG 游戏模块
  玩家 / Boss / GAS 战斗 / 武器 / 连招 / 命中检测
        |
        v
MotionMatchingInCpp 运行时插件
  角色运动 / PreCMC / Traversal / Montage 辅助 / Foley
        |
        v
Unreal Engine
  CharacterMovement / GAS / EnhancedInput / Chooser / PoseSearch / MotionWarping
```

`ZeroG.Build.cs` 依赖 MotionMatchingInCpp。插件没有反向依赖 ZeroG，通用角色和 Traversal 通过接口访问游戏侧能力。插件是运行时模块，`RewindDebuggerVLog` 依赖仅在 Editor 构建启用。

## 角色与运动

继承关系：

```text
ACharacter
  ACharacterBase
    APlayerCharacter
      AZeroGCharacter
```

`AGiant` 从 `ACharacterBase` 扩展 Boss 行为。`ACharacterBase` 保存移动状态、输入及相机相关组件；`PreCMCTick` 在 CharacterMovementComponent 更新前计算相应移动参数。

名称中的 Motion Matching 不意味着插件在 C++ 中实现了整个动画图。源码提供角色状态、接口和动画辅助函数，实际 PoseSearch 数据库、动画蓝图及其连接属于独立 Release 资源，不存入 Git 仓库。

入口文件：

- `Plugins/MotionMatchingInCpp/Source/MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.cpp`
- `Source/ZeroG/Player/ZeroGCharacter.cpp`
- `Source/ZeroG/Boss/Giant.cpp`

## 战斗与 GAS

玩家 ASC 和属性集由 `AZeroGPlayerState` 持有，角色在 possession 或 PlayerState 复制后设置 AbilityActorInfo。GameplayAbility、ComboComponent、WeaponComponent 负责技能流程、动作选择与武器状态。

动作数据由 DataAsset 和 Montage 包装对象提供，两套 Montage Ability 基类保留蓝图父类及事件签名。硬引用和软引用各自解析动作，随后调用 `FZeroGMontagePlayback` 统一提交技能、绑定任务、处理中断和解绑。新增招式优先扩展选招与开播事件，公共播放逻辑只在 `Gameplay/Abilities/MontageAbilityPlayback.h` 维护。软引用加载路径保留同步兜底，不能将整个项目概括为完全异步加载。

命中检测有两条路径：

- `WeaponComponent`：武器插槽及武器运动路径。
- `HitDetectionComponent`：当前骨骼姿态的世界空间插槽链和帧间补偿，支持 Line、Box、Sphere、Capsule。

角色将音效预载和镜头震动限频交给 `FHitFeedback`。玩家与巨人使用 `FAttackStutter` 保存卡刀前的实际速率。定时器只恢复原动画实例中的同一次播放，角色结束时取消定时器。

组件访问按能力拆分。角色继承 `IWeaponCompInterface` 等接口，调用方使用 `IWeaponCompInterface::GetWeaponComponent(Owner)`，缺少该接口或组件时返回空指针。

服务端本地检测和主控客户端的 GAS TargetData 上报共用目标记录。技能激活时重置上下文，按技能句柄、激活预测键和攻击段匹配上报。武器和肢体的检测窗口重叠时共享一段，全部关闭后重新开启才进入下一段。同一段中每个目标只结算一次，剑气持有发射时的记录。伤害效果应用失败时撤回预占。

服务端以自身动画通知打开的检测窗口为准。连招输入窗口决定能否接招，不能代表刀刃正在接触。上报还要满足距离和可受击条件。已经关闭的段即使因网络延迟才收到报告，也不补算伤害。这里没有实现网络回滚。

在项目根目录设置 UE_ROOT 后运行 `bash Scripts/Tests/CombatNetwork.sh`。监听服务器和主控客户端用两次真实轻攻击交换本地命中和上报顺序。加上 `natural` 参数时，由蒙太奇通知控制检测窗口。两种模式都注入命中结果，不测试碰撞几何。脚本核对重复上报、服务端扣血次数和客户端复制的生命值，日志位于 `Saved/CombatAudit/`。

`FWeaponAttackContribution` 按当前武器与已记录贡献的差值修改 ASC 的属性基础值，不把持续 GE 计算后的 CurrentValue 写回基础值。换 Avatar 前结清旧角色贡献，`UnPossessed`、PlayerState 丢失和 `EndPlay` 做幂等清理。

## Traversal

`AZeroGCharacter` 在构造函数中创建原生 `UTraversalComponent`，玩家蓝图继承该组件。旧分包恢复后按 [迁移说明](Traversal.md) 清理旧蓝图组件。玩家输入和战斗规则由 AZeroGCharacter 提供。插件通过 IInterface_PlayerCharacter 读取运动状态与角色准入策略。动画蓝图仍提供 PoseHistory 和交互变换，CHT_TraversalMontages 决定动作类型、蒙太奇及起播时间。

```text
IA_Jump → PawnClientRestart 注册的 Started / Triggered
  BuildTraversalCheckInputs → TryStartTraversal
    EvaluateTraversal → DetectObstacle → CheckClearance → SelectMontage → TagCompare
    BeginTraversal → Motion Warping、胶囊忽略、ASC、移动模式、Montage
    联机请求 → 服务端重新检测 → 确认或撤销预测
    FinishTraversal → 按动作实例释放状态
```

选择成功不会自动发布结果。禁用动作按 Chooser 输出的最终类型检查。原蓝图调用方仍可使用 TryTraversalAction 包装入口。详见[跑酷运行时与回归测试](Traversal.md)。

## 内容契约

代码依赖内容提供角色模型、AnimBlueprint、输入资产、技能 Blueprint、DataAsset、Montage、Chooser 表及关卡对象。`Config` 保存 Gameplay Tags、碰撞通道和 redirects，但这些配置不能代替资源本身。

重新接入内容时，应由使用者确保拥有相应资源权限，并验证挂载路径、父类、属性和 Chooser 上下文一致。恢复 World Partition 地图时，外部 Actor 和外部对象也属于地图内容，不只是单个 `.umap`。

## 验证边界

公开副本已独立通过 Editor/Game 编译，从本次 ZIP 全量恢复内容后四项回归也全部通过，具体环境和结果见 [验证记录](VALIDATION.md)。Traversal 测试依赖 UEFN Mannequin，需要先恢复对应资源；角色构造也保留资产引用。

测试集中验证命中世界空间、武器贡献、武学重置和动作禁用。地图运行、多人 PIE、动画视觉效果、完整烹饪与可运行包仍应分别验证，不能由这四项测试推导通过。
