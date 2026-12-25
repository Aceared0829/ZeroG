# ZeroG 战斗性能采样

## 复测方法

在 Linux 桌面会话中，使用同一份 UE 5.9 源码构建 UnrealInsights 和 ZeroGEditor 的 Development 目标。确保主地图资源已恢复，接通电源，关闭其他重负载进程，等首次着色器编译完成后再比较。脚本会启动独立的渲染进程，自动退出，不需要打开编辑器窗口。

```bash
export UE_ROOT=/mnt/Data/UnrealEngine/UnrealEngine-5.9
Scripts/Tests/ProfileCombat.sh reference
Scripts/Tests/ProfileCombat.sh project
```

`reference` 在本次进程内恢复引擎原始 Epic 档的七个渲染参数，`project` 读取当前项目配置。比较前确认画质为 Epic，避免用户覆盖项干扰。每轮在 `Saved/InsightsAudit` 下生成独立目录，含 `combat.utrace`、游戏和分析日志、三个阶段的 CSV 及 `summary.csv`。可以用 Unreal Insights 的 Timing 视图打开追踪文件，查看 `ZGIdle`、`ZGMove`、`ZGCombat` 三个区域。不同 GPU 后端可能使用不同的队列名，统计脚本目前检查 Vulkan 的 `GPU0-Graphics0`。

采样入口位于 `Source/ZeroG/Tests/CombatInsights.cpp`，仅在包含开发自动化测试的编辑器构建中编译。它还要求独立游戏世界、`-ZeroGProfile` 和显式控制台命令。正常游戏不会注册采样 Tick。场景使用 MainMap 玩家、实际装备能力和 GAS 轻击，在移动段结束后移至测试靶旁，预热攻击后再测战斗。

## 测量口径

2026-12-18，Linux、RTX 4070 Laptop GPU、Vulkan SM6、1920×1080 输出，使用真实 GPU 离屏渲染。固定随机种子和 1/90 秒模拟步长，以保持输入节奏。帧率来自 Insights 的 Game Frames 真实耗时，90 是模拟频率。每轮站立和移动各 450 个模拟帧，战斗 810 个模拟帧。去掉跨区间的首尾帧，两轮各留下 449、449、809 个完整帧。平均 FPS 为 1000 除以平均帧耗时（毫秒）。P95 是帧耗时的第 95 百分位，越小越好。

按原配置、项目配置、项目配置、原配置的顺序运行。两轮同配置的完整帧合并统计。

| 场景 | 原 FPS | 项目 FPS | 原 P95 (ms) | 项目 P95 (ms) |
|---|---:|---:|---:|---:|
| 持剑站立 | 134.04 | 157.04 | 9.23 | 8.08 |
| 持剑移动 | 130.55 | 154.50 | 9.41 | 8.12 |
| 连续轻击 | 107.05 | 124.01 | 11.49 | 10.19 |

四轮都触发了 6 次轻击。前三轮各有 136 次武器检测和 6 次命中，最后一轮为 150 次检测和 9 次命中。固定步长无法消除碰撞、根运动和异步加载差异。只比较第一对同命中次数样本，战斗由 109.90 提升到 124.16 FPS。编辑器独立渲染结果不代表打包版本、多人战斗或其他显卡的表现。

## 决策和边界

战斗中游戏线程有大量等待，第一对样本中武器检测的总耗时折合每帧约 0.009 ms。GPU 上 TSR、Lumen 屏幕探针和半透明光照占用明显。各队列可并发且事件有嵌套，不能直接相加。限制 Chaos 并行度及强制 TSR 全异步没有稳定收益，均未保留。

项目只覆盖 `Config/DefaultScalability.ini` 对应的四个 Epic 画质组，所有使用这些画质组的地图都会生效。调低 TSR 历史分辨率，降低 Lumen 探针、近场遮蔽、反射、半透明光照和云层的采样密度。未改屏幕输出分辨率、布料、战斗采样频率、阴影档及 Niagara 发射率。细边缘和运动中的高光可能更软，反射和间接光细节可能减少。可通过 reference 命令复查原档，或撤销该配置文件恢复项目之前的预设。

本机 Insights 分析器报告了内存标签及 GPU 事件排序诊断，退出时 Vulkan 也在两组中都报告了 64 KiB 未释放缓冲。未使用内存轨迹推断内存收益，GPU 子项仅作定位参考。帧统计与每段游戏记录的模拟帧数、区间时长交叉核对。

## 补充复核

最终脚本单独运行 project 和 reference 两种模式，分别得到 114.70 FPS（9 次命中）和 103.21 FPS（10 次命中）。对照四轮中的第 4 轮原配置，同为 9 次命中时，平均帧率从 104.34 升到 114.70，P95 从 11.70 ms 降到 11.06 ms。补充复跑没有计入上面的四轮汇总。对比时应检查每轮的 `ZGCombat-gt.csv`，用 `AZeroGCharacter::HandleTraceHitCombined` 的 Count 核对实际命中量。

第一次同负载对比中，TSR 的图形队列计时从约 1.83 ms 降至 1.07 ms，Lumen 屏幕探针的计算队列计时从 1.91 ms 降至 1.26 ms。游戏线程的 `GameThreadWaitForTask` 从 3.42 ms 降至 2.29 ms。各项包含调度和等待，不能将差值求和作为帧耗时节省量。
