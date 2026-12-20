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

动作数据由 DataAsset 和 Montage 包装对象提供，源码中仍有两套 Montage Ability 基类，不是已经完全统一的播放架构。软引用加载路径保留同步兜底，不能将整个项目概括为完全异步加载。

命中检测有两条路径：

- `WeaponComponent`：武器插槽及武器运动路径。
- `HitDetectionComponent`：当前骨骼姿态的世界空间插槽链和帧间补偿，支持 Line、Box、Sphere、Capsule。

命中回调进入角色的表现与伤害处理。主控客户端可通过 GAS TargetData 上报命中，服务端执行距离、攻击窗口和可受击状态检查。该实现不等于已经覆盖完整反作弊、网络回滚或所有网络时序。

武器攻击加成按当前武器与已记录贡献的差值修改 ASC 的属性基础值，不把持续 GE 计算后的 CurrentValue 写回基础值。换 Avatar 前结清旧角色贡献，`UnPossessed`、PlayerState 丢失和 `EndPlay` 做幂等清理。

## Traversal

本地 UE 5.9 工作区的 BP_ZeroGPlayerCharacter 在蓝图中配置一个原生 UTraversalComponent。玩家输入和战斗规则由 AZeroGCharacter 提供。插件通过 IInterface_PlayerCharacter 读取运动状态与角色准入策略。动画蓝图仍提供 PoseHistory 和交互变换，CHT_TraversalMontages 决定动作类型、蒙太奇及起播时间。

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
