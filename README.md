# ZeroG

基于 Unreal Engine 5.9 的 C++ 动作游戏技术验证项目，主要研究 GAS 战斗、连招与武器、命中检测、角色运动和 Traversal。

此仓库是基于完整工程提交 `a8f9e8d` 整理的独立源码快照，使用新的 Git 历史，不使用 Git LFS。**Git 仓库不包含项目或插件 Content。可编辑资源通过独立 Release 分包提供，源码和资源恢复到一起才构成完整工程；这不是可直接游玩的游戏安装包。**

## 包含什么

- `Source/ZeroG`：玩家与 Boss、GameplayAbility、属性集、武器和连招组件、命中检测及回归测试。
- `Plugins/MotionMatchingInCpp`：通用角色运动、PreCMC 更新、Traversal、Montage 播放辅助及 Foley 接口。
- `Config`：运行相关配置、Gameplay Tags、输入设置和迁移 redirects。

主要依赖 UE 的 GameplayAbilities、EnhancedInput、PoseSearch、Chooser、MotionWarping 等模块。MotionMatchingInCpp 的完整插件依赖见其 `.uplugin`。仓库不分发引擎、RiderLink 或本机 AI/MCP 工具插件。

实现关系与边界见 [架构说明](Docs/ARCHITECTURE.md)。

## UE 5.9 构建与 Rider 关联

在项目根目录将 `UE_ROOT` 指向 UE 5.9 源码引擎根目录。Linux 上先运行以下命令核对引擎并构建编辑器目标。

```bash
test -f "$UE_ROOT/Engine/Build/Build.version" &&
bash "$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" ZeroGEditor Linux Development -Project="$PWD/ZeroG.uproject"
```

源码引擎的注册 ID 可能因机器而异。关闭 Rider 和编辑器，检查 `~/.config/Epic/UnrealEngine/Install.ini` 中的 `[Installations]`。若本机尚未注册这套引擎，添加以下映射，将等号右侧替换为实际绝对路径。已有同名条目指向其他引擎时不要覆盖。若引擎已有不同 ID，可在本地将 `ZeroG.uproject` 的 `EngineAssociation` 改为该 ID，勿提交本机替换。随后用 Rider 打开 `ZeroG.uproject`。

```ini
01A292B9-F3BE-7BF5-AAE8-3450C43742EB=/absolute/path/to/UnrealEngine-5.9
```

运行项目需要 [UE 5.9 离线资源](Docs/CombatRuntime.md)。恢复旧玩家蓝图后先执行[跑酷组件迁移](Docs/Traversal.md)，避免重复创建组件。下方 5.8.2 的资源与验证记录仅适用于历史快照。

## 历史构建（UE 5.8.2）

环境：Windows、Unreal Engine 5.8.2，以及该引擎支持的 Visual Studio C++ 工具链和 Windows SDK。将 `UE_ROOT` 环境变量指向引擎安装根目录，即包含 `Engine` 的目录。

在 PowerShell 7 中执行：

```powershell
git clone https://github.com/Aceared0829/ZeroG.git
Set-Location ZeroG
pwsh -File .\Scripts\Restore-ProjectContent.ps1
$Project = (Resolve-Path .\ZeroG.uproject).Path
if (-not $env:UE_ROOT) { throw '请先设置 UE_ROOT 环境变量。' }
$Build = Join-Path $env:UE_ROOT 'Engine\Build\BatchFiles\Build.bat'
& $Build ZeroGEditor Win64 Development "-Project=$Project" -WaitMutex
& $Build ZeroG Win64 Development "-Project=$Project" -WaitMutex
```

`ZeroGEditor` 是编辑器目标，`ZeroG` 是游戏目标。C++ 编译不等于内容烹饪、打包或运行验证。源码中保留了原工程的资产引用；启动编辑器或测试时，缺失资产可能产生加载错误。

## 测试与验证

2026-09-07，公开源码副本在 UE 5.8.2 下重新通过 Win64 Development 的 Editor/Game 编译；完整恢复 5,859 个资源后，以下四项回归全部通过，其中两项带警告。2026-09-08 将相同资源重新拆成更小的 ZIP，并再次完成全部文件校验和恢复验证。资源恢复脚本的八组独立回归也全部通过。详见 [验证记录](Docs/VALIDATION.md)。

| 自动化测试 | 覆盖范围 |
| --- | --- |
| `ZeroG.Regression.HitDetection.WorldSpaceSocketsAndSweeps` | 世界空间插槽采样、检测形状与帧间路径 |
| `ZeroG.Regression.WeaponAttackContribution` | 武器贡献幂等、持续 GE、Avatar 交接与清理 |
| `ZeroG.Regression.KongFuResetEffect` | 有效或无效 Avatar 的武学状态重置 |
| `ZeroG.Regression.Traversal.BannedTagsUseChosenAction` | 真实 Traversal 检测和 Chooser 输出后的动作禁用 |

完成编辑器目标构建后，可以用下列命令执行测试并导出报告：

```powershell
$Editor = Join-Path $env:UE_ROOT 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$TestArgs = @(
    $Project, '-unattended', '-nop4', '-NullRHI',
    '-ExecCmds=Automation RunTests ZeroG.Regression',
    '-TestExit=Automation Test Queue Empty',
    "-ReportExportPath=$(Join-Path $PWD 'Saved\Automation')",
    '-stdout', '-FullStdOutLogOutput'
)
& $Editor @TestArgs
```

**Traversal 测试需要 Git 仓库未包含的** `/MotionMatchingInCpp/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin` **资产**，因此不能期待仅克隆源码后直接通过完整测试集。恢复对应 Release 资源后再执行完整测试。其他测试也可能遇到角色构造时的缺失资产日志，应检查各项测试结果与进程日志，不能仅凭命令启动判断成功。

## 当前开发工作区

UE 5.9 的本地资产已整理到 `/Game/ZeroG` 和 `/Game/ThirdParty`。当前主地图为 `/Game/ZeroG/Maps/Main/MainMap`。本地恢复使用 `ContentPacks/manifest.local.json`，需要配套的离线分包。详见[战斗运行时、恢复与测试](Docs/CombatRuntime.md)。

## 内容与 Release

预览版本为 [v0.1.1-editable-preview](https://github.com/Aceared0829/ZeroG/releases/tag/v0.1.1-editable-preview)。资源共 5,859 个文件，原始大小 8,210,036,490 字节，69 个 ZIP 合计 5,367,508,158 字节（约 5.00 GiB）。

该 Release 提供项目 `Content` 和 MotionMatchingInCpp 插件 `Content` 的可编辑资源，保留第三方角色、动画、场景及音频素材；仅排除 `Content/Developers` 中的开发者生成缓存。附件为 `ZeroG-content-12.zip` 至 `ZeroG-content-80.zip` 共 69 个独立 ZIP，配套 `ContentPacks/manifest.json` 中的 SHA256 校验信息。RiderLink、引擎、构建产物和本机工具不包含。

分包编号延续了早期准备过程：12–16 包复用已上传文件，17–80 包替代未发布的大分包。下载清单中的全部 ZIP 即可，不需要 01–11 包。`v0.1.0-editable-preview` 仅保留为早期源码标签，请使用当前版本的源码与资源清单。

获取对应版本的源码后，在仓库根目录用 PowerShell 7 执行：

```powershell
pwsh -File .\Scripts\Restore-ProjectContent.ps1
```

脚本默认读取 `ContentPacks/manifest.json`，下载、核验并按原路径恢复内容，再按上文构建工程。也可下载 Release 对应的源码 ZIP，解压后运行相同脚本。不要只复制 `.umap`，地图的外部 Actor/对象也是工程内容。

每个 ZIP 都能独立解压，解压目标为工程根目录，无需合并分卷。脚本会检查全部 ZIP 和每个文件的 SHA256，已有相同文件会跳过，已有不同文件会报错且不覆盖。默认下载缓存位于 `Saved/ContentDownloads`；资源和缓存约需 13 GiB 空间，编译与派生数据还需额外空间。

旧版预览工程恢复后可在编辑器中手动打开 `/Game/Map/MainMap`。本版本没有验证主地图完整运行，请同时查看下面的已知缺口。

资源包采集自发布时的完整工作区，包含其中尚未进入上游提交的 ExternalActor 修改；源码基准 `a8f9e8d` 不是全部资源的历史标识。资源版本应以该 Release 的清单与校验值为准。

此发布是可编辑工程预览，不是 Cooked Game，也不宣称烹饪、游戏打包或运行体验已通过。资源包基于维护者对原始文件再分发授权的确认制作，本项目未独立核验全部第三方授权；资源仍按原条款使用，不是 MIT 素材库。详见 [第三方说明](THIRD_PARTY_NOTICES.md)。

## 已知缺口

- `CharacterBase` 仍有模型和 `SandboxCharacter_CMC_ABP` 的构造引用；后者在完整工程中也存在路径失配，不能靠源码快照补齐。
- 默认地图需要恢复 Release 内容；预览标签中的 `GameDefaultMap` 指向缺失的 `DefaultLevel`，恢复资源不会自动修正配置。
- `InternationalizationPreset=Chinese` 是保留的既有配置，UE 5.8.2 会报告无效枚举，打包前需要处理。
- Traversal 的源码实现与原 Blueprint 迁移路径曾并存；本仓库没有相应资产，不能据此证明实际输入路径已经完全切换到 C++。
- 四项回归不替代完整地图、联网、动画表现、烹饪和游戏包启动验证。

## 许可

项目自有代码及文档采用 [MITNC-1.0](LICENSE)。此前版本已授予的许可继续按当时的条款适用。保留 Epic Games 版权声明的八个样板文件不在本项目 MITNC-1.0 授权范围内；引擎及第三方内容按其各自适用的授权处理。具体范围见 [第三方说明](THIRD_PARTY_NOTICES.md)。
