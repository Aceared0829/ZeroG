# 玩家跑酷运行时和验证

本说明对应 UE 5.9 Linux 与 `ContentPacks/manifest.local.json`。玩家蓝图和动画资产通过本地离线分包交付。AZeroGCharacter 在构造函数中创建唯一的 TraversalComp。恢复旧分包后，先编译 ZeroGEditor，再从项目根目录运行以下命令移除玩家蓝图的旧 Traversal 组件。若组件参数不同，脚本会停止并报告差异。

```bash
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/ZeroG.uproject" -unattended -nullrhi -nosound -nop4 -EnablePlugins=PythonScriptPlugin -run=pythonscript -script="$PWD/Scripts/MigrateTraversal.py"
```

插件示例 SandboxCharacter_CMC 仍引用旧蓝图，不能直接删除这些共享资产。

## 输入和判定

- 角色在父类 PawnClientRestart 完成蓝图输入注册后，仅替换当前玩家绑定到 IA_Jump 的事件。Started 先尝试跑酷，失败时沿用普通跳跃回退。已在动作中时不会起跳。Triggered 从下一帧开始持续尝试，支持空中追抓。松开或取消时停止重试。
- StandingReach 和 RunningReach 默认是 75 与 350 cm。前向速度在 0 到 500 cm/s 间线性插值，倒退和横移不增加距离。地面胶囊半径 30 cm、半高 60 cm。空中半高 86 cm，前探终点额外抬高 50 cm。
- ZeroG 的 CanStartTraversal 限制 Combo.Attack 和 Combo.Dodge 标签下的动作。CantTraversal 是障碍 Actor 禁用标签。Banned、Hurdle、Vault、Mantle 同时支持 Actor 与组件标签。
- EvaluateTraversal 会设置动画交互变换，供 Pose Search 选择起始姿势。它不会启动蒙太奇或写入已执行动作。比较选择器时使用独立回放。
- 对有 FrontLedge 窗口的地面移动动作，若选择器给出的助跑段比到障碍的剩余距离更长，则按 Distance_From_Ledge 曲线向前寻找起始帧。无曲线时使用根运动位移和胶囊半径估计撑手空间。起始帧不会被提前，也不会越过第一个前缘修正窗口的起点。空中追抓已经完成了起跳和接近障碍的过程。当选择器给出的起点早于前缘修正窗口时，直接从该窗口起点播放，避免重复执行起跳前的根运动。若没有窗口或起点已在窗口内，则保留选择器结果。
- 跑酷过程中武器由 WeaponComponent 临时挂回收纳插槽，结束后恢复到手部插槽，过渡用时 0.12 秒。该过程不经过装备提交，不改变 CurrentWeapon 和攻击力。攻击检测开始时会立即完成回手。
- BeginTraversal 使用角色胶囊忽略命中的组件，保留原有忽略项。动画根运动缩放保持 1。完成时 Vault 进入下落，其余进入行走。取消、中断和失败时，若移动模式仍由跑酷控制，恢复先前模式。旧回调通过动作序号隔离。
- 拥有者先本地播放。服务端使用自己的探测、角色策略与 Chooser 验证动作和前缘位置，允许每轴 30 cm 差异，并广播服务端结果。客户端按请求序号处理确认或拒绝。原生路径不再临时开启客户端位置权威。

## 重跑测试

在工程根目录设置 UE_ROOT 为包含 Engine 的目录，使用已恢复本地资源的工程。每项使用独立进程。

```bash
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" ZeroGEditor Linux Development -Project="$PWD/ZeroG.uproject" -WaitMutex
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"
"$editor" "$PWD/ZeroG.uproject" -NullRHI -unattended -nop4 -NoSaveConfig \
  '-ExecCmds=Automation RunTests ZeroG.Regression;Quit' -ReportExportPath="$PWD/Saved/TraversalAudit/Regression"
Scripts/Tests/Traversal.sh -TraversalProbe
Scripts/Tests/Traversal.sh -TraversalDirect
Scripts/Tests/Traversal.sh
"$editor" "$PWD/ZeroG.uproject" -NullRHI -unattended -nop4 -NoSaveConfig \
  -ExecutePythonScript="$PWD/Scripts/Tests/TraversalPIE.py"
Scripts/Tests/TraversalNetwork.sh listen
TRAVERSAL_LOSS=2 Scripts/Tests/TraversalNetwork.sh dedicated
Scripts/Tests/TraversalRender.sh all
```

| 测试 | 断言 |
|---|---|
| ZeroG.Regression.Traversal | 临时物理世界中的探测参数、边缘宽度、头顶阻挡、禁用标签、缺少选择器或播放条件时的失败结果 |
| TraversalProbe | 正式选择器在独立场地选择三类动作，角色没有进入执行状态 |
| TraversalDirect | 直接启动、重复请求、中断、取消、碰撞忽略和立即重试 |
| 默认 Traversal.sh | 真实空格键输入，平地、矮栏、落差、平台、禁用障碍、起跳后出现平台。检查武学、易武、闪避状态下的限制 |
| TraversalPIE | 主地图玩家仅保留一个已复制原生跑酷组件，绑定正式选择器。检查输入后的起跳和落地 |
| TraversalNetwork.sh | 监听服务器或编辑器专用服务器和两个客户端，操作端传入 -PktLag=40。验证自然生成、服务端拒绝后重试、三端越障、各自的 HUD 数量和归属 |
| TraversalRender.sh | Vulkan 离屏渲染，真实主地图角色、根运动和武器。按步态与动作组合生成帧序列、轨迹日志和视频 |

## 联机启动

MainMap 的四个 PlayerStart 是 World Partition 常驻外部 Actor。优先使用空闲的 ZeroG.Primary，其他玩家从未占用且无阻挡的 ZeroG.Party 中选择。测试先确认每位控制器已经拥有角色且出生点互异，再把远端角色移动到临时跨栏测试区。没有可用的自定义点时仍使用引擎默认选择。其他关卡与 Play From Here 沿用默认逻辑。

PC_ZeroPlayerController 只配置资源条和连招调试控件的类，不自动接管玩家 0 的输入。AZeroGController 等待本地玩家、Pawn 和 PlayerState 就绪，并在换角色时清理旧控件。专用服务器不运行训练目标的镜头朝向更新。独立的编辑器 -server 进程加载 MainMap 时关闭仅供渲染的 HLOD 单元，避免请求已被服务端过滤的代理 Actor。客户端、共享 PIE 和打包构建不执行此命令。

脚本输出在 Saved/TraversalAudit。检查 TRTEST PASS、TraversalPIE PASS、TRNET rejection restored state 和三份 TRNET PASS。服务器模式依赖本地的 UnrealEditor-Cmd，并非单独打包的 Server Target。TRAVERSAL_LOSS 只为操作客户端指定模拟丢包百分比。默认端口 17973，可用 TRAVERSAL_TEST_PORT 覆盖。

## 渲染验收

在带 Vulkan 驱动的 Linux 机器运行，需要 Python 3、FFmpeg 和 libx264。传入 0、1、2 可单独录制空手、武当剑、大剑。每个视频按步行、跑步、冲刺分组，每组依次为跨栏、翻越落差、攀爬平台。测试通过角色移动输入驱动实际步态，并通过空格触发。相机侧后方跟拍，固定模拟 60 Hz，每三帧保存一帧，输出 960 × 540、20 fps。使用镜头跟拍可以直接观察撑手、越障、落地后继续移动及武器挂接。此帧率不代表 GPU 性能。

CheckTraversalFrames.py 对每条直线测试道检查胶囊和重定向网格骨盆相对先前最远前进位置的回退距离。12 cm 是针对这组固定场景的回归门槛，允许攀爬撑手时少量重心移动。动作类型、落地和武器收放分别由测试进程断言。运行时如果没有录制帧、状态未恢复或回退超限，脚本以非零退出。仍需人工复查刀身、衣物和手掌接触等局部视觉细节。


## 主地图空中追抓回归

执行 `Scripts/Tests/TraversalRender.sh rails`，使用主地图 Cube4 和 Cube3 原有的窄栏与玩家相机。角色分别从两个方向接近障碍，在地面直接跨栏或提前起跳并按住空格一秒，覆盖普通跑和冲刺输入。每个模拟帧将胶囊、重定向骨盆和相机投影到接近方向，写入 TRRAIL。录制两条中等高度追抓路线，其他路线保留逐帧日志。

追抓期间，胶囊和相机的累计回退分别不得超过 2 cm。撑手时骨盆会随躯干抬高而后移，单帧后移限制为 3 cm，累计限制为 20 cm。该判定适用于 60 和 120 Hz 的主地图追抓测试。原先固定直线测试道的 12 cm 判定保持不变。测试还要求选择追抓动作、落地、帧号连续，避免只验证落点而漏掉中间回拉。

## 白色高台跳抓

执行 `Scripts/Tests/Traversal.sh canopy`，在 MainMap 的双柱高台前朝 -Y 测试。角色使用真实跳跃输入、正式 Chooser 和蒙太奇。台面后方存在横梁，横向胶囊扫描无法通过整个台面时，使用前缘到该扫描碰撞点的水平距离作为可用深度，保留前缘并取消后缘。前缘上方若被挡住仍然拒绝攀爬。

脚本检查近距离原地起跳和助跑跳抓能否爬上约 247 cm 高的台面，并在动作结束后恢复行走。另有三个起跳时机过早或助跑不足的对照组，要求角色正常跳跃落地且不吸附到高台。日志中的 `top=1` 表示角色落稳在台面上，最终检查 `CANOPY PASS`。
