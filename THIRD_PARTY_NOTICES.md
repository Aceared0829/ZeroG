# 第三方与许可范围

## 项目自有部分

本仓库根目录的 `LICENSE` 适用于项目自有代码与文档。该 MITNC-1.0 授权不覆盖 Unreal Engine 本体、第三方代码、第三方素材，或下列保留其他版权声明的文件。此前版本已授予的许可继续按当时的条款适用。

## Epic Games 样板文件

以下八个文件保留原有 `Copyright Epic Games, Inc. All Rights Reserved.` 声明，不改写为项目作者版权，也不纳入本项目的 MITNC-1.0 授权范围：

- `Source/ZeroG.Target.cs`
- `Source/ZeroGEditor.Target.cs`
- `Source/ZeroG/ZeroG.Build.cs`
- `Source/ZeroG/ZeroG.cpp`
- `Source/ZeroG/ZeroG.h`
- `Plugins/MotionMatchingInCpp/Source/MotionMatchingInCpp/MotionMatchingInCpp.Build.cs`
- `Plugins/MotionMatchingInCpp/Source/MotionMatchingInCpp/MotionMatchingInCpp.cpp`
- `Plugins/MotionMatchingInCpp/Source/MotionMatchingInCpp/MotionMatchingInCpp.h`

这些文件按其适用的 Epic 授权处理。根目录的 MITNC-1.0 文件仅说明项目自有部分的授权。

## 引擎与插件依赖

源码使用 Unreal Engine API，并声明 GameplayAbilities、PoseSearch、Chooser、MotionWarping 等引擎模块或插件依赖。使用者应自行安装相应引擎和依赖，并遵守其适用条款。本仓库不包含引擎源码或二进制分发包，也不分发 RiderLink、AI 助手或 MCP 工具插件。

## 独立 Release 资源

Git 仓库没有 `Content` 或插件 `Content`。`v0.1.1-editable-preview` 通过独立 ZIP 分包提供项目及插件的可编辑内容，包含角色、动画、MetaHuman、场景、音频、特效和相关工程资产，仅排除开发者生成缓存。具体文件和校验值见 `ContentPacks/manifest.json`。

维护者已确认这些原始资源具备本次再分发授权，发布据此安排；本项目没有独立核验全部第三方资源的授权链，也不以此文档保证每项资源的授权范围。

第三方资源仍受其原始许可、来源条款和权利人约定约束，不适用项目代码的 MITNC-1.0 许可。下载可编辑工程不意味着获得独立售卖、转授权或无限制分发素材的权利。使用者应按各资源原条款确认自己的使用范围，不能把此 Release 当作 MIT 素材库。

本次交付为可编辑工程资源，不是已烹饪游戏包；原始资源与可运行游戏是不同交付物，其授权和验证范围应分别处理。RiderLink 及本机工具插件不在分发范围内。
