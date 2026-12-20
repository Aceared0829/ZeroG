# 武当剑武学与易武

## 操作

- 按 1 拔武当剑。原有轻击五段、切手三段和长按蓄力重击保留。
- 按 Q 出第一剑。第一剑挥出后约 0.5 到 1.05 秒内再按 Q 可以直接接突进斩，过早输入不会缓存。第一剑完整收招后，在 8 秒续招期内也可继续第二段。
- 第二剑出招后立即进入 6 秒正式冷却。第一段未续时，8 秒到期后才进入这 6 秒冷却。切换武器清空武学段数，不允许把第二段带到另一把武器上。
- 按 E 释放独立的特殊武学，冷却 6 秒。保留原有 E 交互映射。武学动作的衔接窗口可接轻击、切手和闪避，Q 的衔接窗口还允许转入 E。
- 手持武当剑时按 Tab，踏步换入大剑打出重斩，随剑释放琥珀色宽刃剑气。出招约 0.86–1.58 秒后可再次按 Tab，切回武当剑反手挑斩。命中停顿会稍微推迟衔接窗口。持大剑时也可直接按 Tab 切入武当剑。

## 调参

在 `/Game/ZeroG/Combat/Combo/Data/DA_ComboOfWuDangSword` 指定动作类。下表中的倍率和播放速度在 `/Game/ZeroG/Combat/Combo/Actions/WuDangSword` 的各个包装蓝图上配置。判定时间按原始蒙太奇时间轴计，实际播放时长受速度和命中停顿影响。

| 操作 | 动作 | 动画来源 | 剑刃判定区间（秒） | 蒙太奇速度 | 伤害倍率 | 最大追踪距离（cm） |
|---|---|---|---:|---:|---:|---:|
| Q 首段 | AM_WuDang_Q1 | Slice01 横斩 | 0.28–0.53 | 1.10 | 1.35 | 245 |
| Q 续段 | AM_WuDang_Q2 | Stabbing01 低身直刺 | 0.85–1.13 | 1.49 | 1.85 | 330 |
| E | AM_WuDang_Special | Chopping 举剑下劈 | 0.41–0.74 | 1.19 | 2.25 | 345 |
| Tab 切入武当剑 | AM_WuDang_Switch | ReverseFlicking 反手挑斩 | 0.45–0.67 | 1.21 | 1.05 | 220 |

大剑易武技由 `DA_ComboOfGreatSword` 的 `SwitchWeaponAttackClass` 指向 `UGM_GSSwitchAttack`。蒙太奇 `AM_GreatSword_Switch` 使用 GreatSword_Attack18，播放速度 1.18 倍，0.53–0.96 秒判定，伤害倍率 1.65，最大追踪距离 310 cm。剑气速度 17.5 m/s，宽度 180 cm，射程 10 m。

武当剑四招在蒙太奇的剑刃检测通知上配置浅色刀光，挥剑声按各自的动作取样。剑刃命中与剑气命中共用青白碎光。普通攻击沿用现有的命中 Gameplay Cue。

蒙太奇位于 `/Game/ZeroG/Combat/Combo/Montages/WuDangSword`，使用项目内的根运动序列。原始第三方序列未改动。输入由 Enhanced Input 处理，技能激活与冷却由 GAS 处理，武器组件提交装备状态，命中走已有武器检测和角色结算。技能缓存只在运行时生成，不序列化到数据资产。

## 远程剑气

Q 的两段、E 和切入武当剑的 Tab 在剑刃判定窗口开启时都会放出剑气。剑气从出招时的位置沿角色朝向飞行，按 **1000 cm（10 米）**计算射程。碰到墙或其他挡路的物体便停止，波刃在约 0.24 秒内碎成光点淡出。超过射程也会消散。剑气击中敌人时短促闪亮后碎开。

剑气使用青白色多层弧刃，叠加 sA_SwordTrailSet 的流动纹理、刀光与折射拖尾。出招初段采样武器 End 插槽相对角色的位移，投影到飞行方向垂直平面，结合蒙太奇通知中的 Initial Angle 决定波刃倾角。Q2 直刺的横向变化较小，使用较低的跟随权重。每招可以通过 Visual 中的 Trail 和 Tint 单独调整。倾角只影响表现，碰撞范围仍由速度和宽高配置控制。

剑气在服务器做扫掠，由已有的 GAS 伤害效果结算，发射时保存这次攻击的属性。同一招的剑刃和剑气共用命中记录，同一目标至多结算一次。服务器复制波刃及消散状态供客户端显示。

### 剑气残影和气流

四段武学的 Visual.WakeMaterial 指向 M_SwordQiWake。飞行时约每隔 46 cm 在世界空间留下残影，出剑和消散各产生一次风压环。地面探测按约 160 cm 的移动间隔触发，离地 170 cm 以内且表面朝上时才产生尘雾。光丝的生成密度、长度及脱离速度随飞行速度变化。

本地表现组件共用一套实例化面片，单道剑气最多 36 个实例。专用服务器跳过该组件。控制台输入 `ZeroG.SwordQi.Wake 0` 可对后续剑气关闭四层附加效果，输入 `ZeroG.SwordQi.Wake 1` 恢复。射程、碰撞和伤害由原有剑气逻辑处理。

## 独立运行验收

在 Linux 上构建 ZeroGEditor Development，恢复当前本地资源，在工程根目录执行以下脚本。它会独立启动 MainMap，模拟 2、Tab、Q、E，检查过早输入、收招、正式冷却、自然超时、易武起手期间的重复输入拦截，以及四招对训练靶的实际扣血记录。

```bash
export UE_ROOT=/mnt/Data/UnrealEngine/UnrealEngine-5.9
./Scripts/Tests/WudangCombat.sh melee
./Scripts/Tests/WudangCombat.sh range
./Scripts/Tests/WudangCombat.sh chain
./Scripts/Tests/WudangCombat.sh swap
./Scripts/Tests/WudangCombat.sh swap-range
```

双向易武测试先确认按 R 不切换，再用 Tab 切入大剑并切回武当剑。远程模式还检查四招的远距离扣血、超出射程及墙体阻挡。测试入口只编入带开发自动化测试的编辑器，并要求独立游戏、显式测试参数和控制台命令。脚本结果只代表单机输入和本地 GAS 结算。
