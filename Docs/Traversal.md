# 玩家跑酷运行时和验证

本说明对应 UE 5.9 Linux 与 `ContentPacks/manifest.local.json`。玩家蓝图和动画资产通过本地离线分包交付。只更新源码时，旧玩家蓝图仍可能包含旧组件。插件示例 SandboxCharacter_CMC 仍引用旧蓝图，不能直接删除这些共享资产。

## 输入和判定

- 角色在父类 PawnClientRestart 完成蓝图输入注册后，仅替换当前玩家绑定到 IA_Jump 的事件。Started 先尝试跑酷，失败时沿用普通跳跃回退。已在动作中时不会起跳。Triggered 从下一帧开始持续尝试，支持空中追抓。松开或取消时停止重试。
- StandingReach 和 RunningReach 默认是 75 与 350 cm。前向速度在 0 到 500 cm/s 间线性插值，倒退和横移不增加距离。地面胶囊半径 30 cm、半高 60 cm。空中半高 86 cm，前探终点额外抬高 50 cm。
- ZeroG 的 CanStartTraversal 限制 Combo.Attack 和 Combo.Dodge 标签下的动作。CantTraversal 是障碍 Actor 禁用标签。Banned、Hurdle、Vault、Mantle 同时支持 Actor 与组件标签。
- EvaluateTraversal 会设置动画交互变换，供 Pose Search 选择起始姿势。它不会启动蒙太奇或写入已执行动作。比较选择器时使用独立回放。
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
Scripts/Tests/TraversalNetwork.sh
```

| 测试 | 断言 |
|---|---|
| ZeroG.Regression.Traversal | 临时物理世界中的探测参数、边缘宽度、头顶阻挡、禁用标签、缺少选择器或播放条件时的失败结果 |
| TraversalProbe | 正式选择器在独立场地选择三类动作，角色没有进入执行状态 |
| TraversalDirect | 直接启动、重复请求、中断、取消、碰撞忽略和立即重试 |
| 默认 Traversal.sh | 真实空格键输入，平地、矮栏、落差、平台、禁用障碍、起跳后出现平台。检查武学、易武、闪避状态下的限制 |
| TraversalPIE | 主地图玩家仅保留一个已复制原生跑酷组件，绑定正式选择器。检查输入后的起跳和落地 |
| TraversalNetwork.sh | 本机监听服务器和两个客户端，玩家进程传入 -PktLag=40。服务端先单独禁止障碍，验证客户端回退后再次跨栏，三端观察动作与最终位置 |

脚本输出在 Saved/TraversalAudit。检查 TRTEST PASS、TraversalPIE PASS、TRNET rejection restored state 和三份 TRNET PASS。主地图原点可能与地形碰撞，测试在临时世界为缺少角色的玩家重新指定生成点。联机用例聚焦跨栏，未覆盖专用服务器、断线重连和所有动画组合。NullRHI 可验证动画状态及位移，不提供画面观感验收。
