// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

#include "DataAsset_BossComboOfMontage.generated.h"

class UGameplayMontage;
struct FStreamableHandle;

/**
 * Boss 连招蒙太奇数据资产（新架构 — 软类引用 + 延迟实例化）
 *
 * 与 DataAsset_ComboOfMontage 类似，但简化了攻击类型分类：
 * - Boss 不需要 Light/Special/Heavy/KongFu 等细粒度攻击类型
 * - 所有 Boss 攻击蒙太奇平铺在一个 TArray 中
 * - 提供随机选取功能（Boss AI 的行为树入口使用）
 *
 * == 加载链路 ==
 * 持有者引用 DataAsset → LoadAllClassesAsync() 异步加载 UClass
 *   → NewObject 实例化 → 写入 TObjectPtr 运行态字段
 *
 * @see UGameplayMontage
 * @see UDataAsset_ComboOfMontage
 */
UCLASS(Blueprintable, BlueprintType, DisplayName="Boss连招蒙太奇数据资产")
class ZEROG_API UDataAsset_BossComboOfMontage : public UDataAsset
{
	GENERATED_BODY()

public:
	// ═══════════════════════════════════════════════════════
	// 蓝图可编辑 — 设计师配置 UGameplayMontage 子类
	// ═══════════════════════════════════════════════════════

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Config", DisplayName="Boss攻击蒙太奇类")
	TArray<TSoftClassPtr<UGameplayMontage>> BossAttackClasses;

public:
	// ═══════════════════════════════════════════════════════
	// 运行态实例 — NewObject 实例化后存储于此
	// ═══════════════════════════════════════════════════════

	UPROPERTY()
	TArray<TObjectPtr<UGameplayMontage>> BossAttackMontages;

public:
	// ═══════════════════════════════════════════════════════
	// 异步加载
	// ═══════════════════════════════════════════════════════

	/** 异步加载所有 Boss 攻击蒙太奇的 BP 类并实例化 */
	TSharedPtr<FStreamableHandle> LoadAllClassesAsync(TFunction<void()> OnLoaded);

	/** 同步加载所有 Boss 攻击蒙太奇的 BP 类并实例化（兜底用，阻塞主线程） */
	void LoadAllClassesSync();

public:
	// ═══════════════════════════════════════════════════════
	// 查询接口
	// ═══════════════════════════════════════════════════════

	/** 随机获取一个已实例化的 Boss 攻击蒙太奇 */
	UFUNCTION(BlueprintPure, Category="Boss攻击数据资产")
	UGameplayMontage* GetRandomBossAttackMontage() const;

	/** 检查是否所有蒙太奇类已实例化完毕 */
	UFUNCTION(BlueprintPure, Category="Boss攻击数据资产")
	bool IsAllMontagesReady() const;

private:
	// ═══════════════════════════════════════════════════════
	// 内部工具
	// ═══════════════════════════════════════════════════════

	void CollectPendingClassPaths(TSet<FSoftObjectPath>& OutPaths) const;
	void InstantiateLoadedClasses();
};
