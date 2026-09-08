# 预览版本验证

日期：2026-09-07（UE 构建与回归）及 2026-09-08（小分包与恢复校验）。对象：独立公开源码副本和 `v0.1.1-editable-preview` 资源清单，不是原目录的旧二进制。

## 构建

- Windows，Unreal Engine 5.8.2，CL 56702186。
- `ZeroGEditor Win64 Development`：91 个构建动作，成功。
- `ZeroG Win64 Development`：93 个构建动作，成功。
- 未包含 RiderLink 或本机 AI/MCP 工具插件。
- 禁用非必要的 Android File Server 后再次完成两个目标构建和全部 UE 回归，配置未再生成本机令牌。

## 资源恢复

- 69 个 ZIP，总计 5,367,508,158 字节。
- 恢复 5,859 个文件，总计 8,210,036,490 字节。
- 使用公开恢复脚本的 `-CacheOnly` 模式，在独立源码目录中完整解包；所有 ZIP 和全部文件的大小、SHA256 均匹配清单。
- 初次 16 包恢复后完成了 UE 回归；随后原大包上传遇到约 300 秒连接中断，将相同内容重新拆为 69 包，并在空目录重新执行完整恢复。新旧清单的所有文件 path/size/SHA256 完全一致，C++ 和资源内容未改变，不以分包调整宣称新增 UE 运行验证。
- 保留项目和插件的可编辑资产，包括第三方内容；仅排除开发者生成缓存。
- 源码基准为 `a8f9e8d5c6751c17f710e62806df4dce9a52ea82`；资产取发布工作区，具体差异由清单的 `modifiedAssetPaths` 记录。

恢复脚本八组独立测试全部通过：有效恢复与幂等、ZIP 篡改、清单及 ZIP 路径穿越、已有文件冲突保护、单文件摘要预检、重复项与大小写冲突、绝对路径拒绝、目录 junction 拒绝。测试命令：

```powershell
pwsh -File .\Scripts\Tests\Restore-ProjectContent.Tests.ps1
```

## UE 自动化

在恢复完成的公开副本运行 `Automation RunTests ZeroG.Regression`。最终报告生成于 UTC 08:38:19，进程退出码 0；报告中成功 2、带警告成功 2、失败 0、未运行 0。

| 测试 | 结果 | 警告数 |
| --- | --- | --- |
| `HitDetection.WorldSpaceSocketsAndSweeps` | Success | 0 |
| `Traversal.BannedTagsUseChosenAction` | Success | 0 |
| `KongFuResetEffect` | Success | 1 |
| `WeaponAttackContribution` | Success | 13 |

后两项在无完整关卡的测试夹具中构造角色，警告包括空 PlayerState、未配置默认属性和现有初始化日志。测试明确匹配并处理既有缺失 `SandboxCharacter_CMC_ABP` 的构造日志；通过不表示该资源引用已修好，也不表示工程没有其他日志问题。

## 未验证或已知失败

- 本次交付不是 Cooked Game，不包含玩家双击运行包。
- 原完整工程的 BuildCookRun 曾在 Cook 阶段失败；公开副本未重新执行全量 Cook。已知问题包括无效 `InternationalizationPreset=Chinese`、缺失默认地图引用、动画蓝图路径失配和既有构造 ensure。
- 主地图完整运行、动画视觉效果、多人 PIE、联网玩法和打包游戏启动没有由本次验证覆盖。
- GitHub 附件上传与本地还原是不同验证步骤；已公开文件及其服务端状态以 Release 页面为准。
