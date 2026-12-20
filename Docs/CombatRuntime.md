# 战斗运行时与本地资源

本文对应 UE 5.9 Linux 开发工作区。公开预览版的验证记录见 [VALIDATION.md](VALIDATION.md)。

## 装备状态与命中

- 动画通知从当前骨骼网格的拥有者解析攻击接口。通知对象可以被多个角色共用，不能保存某个角色的组件指针。
- 拔剑、收剑和易武技通过 `UWeaponComponent::CommitWeaponChange` 提交挂接和装备状态。挂接成功后才广播 `OnUpdateWeapon`。角色监听变化，刷新连招和武器攻击贡献。角色初始化、换 Avatar 和清理仍独立处理 ASC。
- 连招组件在初始化时按 DataAsset 去重，完成异步实例化后统一预载动画。闪避资源、武器姿势和命中音效分别由使用它们的组件或角色持有，动画线程查询姿势时不加载资源。
- 武器通知窗口控制武器检测 Tick。每次采样读取一次武器变换，按插槽顺序检测当前刀刃和上一帧到当前帧的运动路径。窗口内复用命中缓冲，按目标去重。肢体检测仍按骨骼姿态采样，保留原有检测间隔与补偿逻辑。
- 服务器成功应用攻击 Gameplay Effect 后，由攻击者的 PlayerController 向拥有者播放镜头震动。角色蓝图的 `Combo > Camera` 可设置 `Hit Camera Shake Class` 和 `Hit Camera Shake Scale`。默认强度 1，设为 0 可关闭。默认震动持续 0.14 秒，0.06 秒内只触发一次，不合并伤害。
- 游戏规则留在 ZeroG 模块。MotionMatchingInCpp 提供通用运动能力，不反向引用游戏模块。

## 资源归属

项目资产放在 `/Game/ZeroG`，第三方资产按资源包放在 `/Game/ThirdParty`，地图由 World Partition 管理外部对象。主地图为 `/Game/ZeroG/Maps/Main/MainMap`，测试地图为 `/Game/ZeroG/Maps/Tests/TryMap`。

本地离线快照使用 `ContentPacks/manifest.local.json` 和 `Saved/ContentDownloads` 中清单列出的 58 个 ZIP。快照没有发布到 GitHub。保留这些文件和当前源码配置后，可在工程根目录用 PowerShell 7 离线恢复到一个已创建的空目录。目标示例为 `../ZeroG-Restore`。

```powershell
New-Item -ItemType Directory -Path ../ZeroG-Restore
pwsh -File ./Scripts/Restore-ProjectContent.ps1 -ProjectRoot ../ZeroG-Restore -CacheOnly -ManifestPath ./ContentPacks/manifest.local.json -CacheDirectory ./Saved/ContentDownloads
```

旧 Release 的 `manifest.json` 仍然对应旧目录，不能混用。清理 Saved 前另存本地分包和备份。

## 复查

在 UE_ROOT 指向引擎根目录的 Linux 环境中，从项目目录运行。使用独立编辑器进程，避免干扰交互式 PIE。

```bash
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"
"$editor" "$PWD/ZeroG.uproject" -NullRHI -unattended -nop4 -NoSaveConfig \
  '-ExecCmds=Automation RunTests ZeroG.Regression;Quit' -ReportExportPath="$PWD/Saved/CombatTests"
"$editor" "$PWD/ZeroG.uproject" -NullRHI -unattended -nop4 -NoSaveConfig \
  -ExecutePythonScript="$PWD/Scripts/Tests/WeaponPosePIE.py"
```

检查自动化报告的失败数和日志中的 `WeaponPosePIE PASS`。姿势测试在独立的主地图 PIE 中通过实际装备能力切换武当剑、大剑和空手，检查站立、移动和 GC 后的动画引用。测试要求主地图正常生成角色。实际持械越障的渲染检查见[跑酷验收](Traversal.md)。
