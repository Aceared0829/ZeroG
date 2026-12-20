// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MontageData.h"
#include "DataAsset_ComboOfMontage.generated.h"

class UGameplayMontage;

/**
 * 攻击招式类型枚举
 *
 * 标识连招数据资产中各类攻击招式：
 * - 带 TArray 的为多段连击（轻攻击、切手击、武学技）
 * - 单值的为单段攻击（重攻击系列、特殊技、易武技）
 */
UENUM(BlueprintType, DisplayName="连招攻击类型")
enum class EComboAttackType : uint8
{
	LightAttack            UMETA(DisplayName="轻攻击"),
	SpecialAttack          UMETA(DisplayName="切手击"),
	HeavyAttack            UMETA(DisplayName="重攻击起手"),
	HeavyAttackCharge      UMETA(DisplayName="重攻击蓄力"),
	HeavyAttackRelease     UMETA(DisplayName="重攻击释放"),
	KongFuAttack           UMETA(DisplayName="武学技"),
	SpecialKongFuAttack    UMETA(DisplayName="特殊技"),
	SwitchWeaponAttack     UMETA(DisplayName="易武技"),
	Count                  UMETA(Hidden),
};

/**
 * 连招蒙太奇数据资产（软类引用 + 延迟实例化）
 *
 * ★★★ 加载方式（重要）★★★
 *
 * 本 DataAsset 不会自动加载——必须有外部组件显式持有它的引用。
 * 使用方（推荐 ComboComponent）请二选一：
 *
 * ─── 方案 A：硬引用（简单，但会同步加载） ────
 *  UPROPERTY(EditAnywhere, BlueprintReadWrite)
 *  TObjectPtr<UDataAsset_ComboOfMontage> ComboOfMontageDataAsset;
 *  // 组件创建/世界加载时，UE 自动把 DataAsset 带进内存
 *  // 在合适的时机（比如武器切换后）调用：
 *  ComboOfMontageDataAsset->LoadAllClassesAsync(OnLoaded);
 *
 * ─── 方案 B：软引用 + 异步加载（推荐启动不卡顿） ────
 *  UPROPERTY(EditAnywhere, BlueprintReadWrite)
 *  TSoftObjectPtr<UDataAsset_ComboOfMontage> ComboOfMontageDataAsset;
 *  // BeginPlay 时自己异步加载 DataAsset：
 *  TArray<FSoftObjectPath> Paths = { ComboOfMontageDataAsset.ToSoftObjectPath() };
 *  UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths,
 *  FStreamableDelegate::CreateUObject(this, &ThisClass::OnComboAssetLoaded));
 *  // 回调中再调用：
 *  ComboOfMontageDataAsset.Get()->LoadAllClassesAsync(OnClassesLoaded);
 *
 * ═══════════════════════════════════════════════════════════
 *
 * == 双字段架构 ==
 * ｜ 蓝图可编辑（TSoftClassPtr）    ｜ public TObjectPtr              ｜
 * ｜ 设计师配置 BP 类                │ NewObject 实例化，其他类可直接访问 ｜
 *  HeavyAttackStartClass             HeavyAttackStartMontage
 *  LightAttackClasses[]              LightAttackMontages[]
 *
 * == 完整使用示例 ==
 *  // 1. 加载所有攻击类的 BP 并实例化
 *  TWeakObjectPtr<UDataAsset_ComboOfMontage> SafeRef(this);
 *  Asset->LoadAllClassesAsync([SafeRef]()
 *  {
 *      if (!SafeRef.IsValid()) return;  // ← 防悬挂
 *      UDataAsset_ComboOfMontage* Asset = SafeRef.Get();
 *
 *      // 2. 直接读取实例字段
 *      UGameplayMontage* Montage = Asset->LightAttackMontages[0];
 *
 *      // 或用 GetMontagesByType() 按类型取
 *      TArray<UGameplayMontage*> Montages = Asset->GetMontagesByType(EComboAttackType::KongFuAttack);
 *  }));
 *
 * == 加载链路 ==
 * 持有者引用 DataAsset → 加载 DataAsset（轻量，仅 TSoftClassPtr 元数据）
 * → LoadAllClassesAsync() 异步加载 UClass → NewObject 实例化 → 写入 TObjectPtr
 */
UCLASS(Blueprintable, BlueprintType, DisplayName="连招蒙太奇数据资产")
class ZEROG_API UDataAsset_ComboOfMontage : public UDataAsset
{
	GENERATED_BODY()

public:
	// ═══════════════════════════════════════════════════════
	// 蓝图可编辑 — 设计师配置 UGamplayMontage 子类
	// ═══════════════════════════════════════════════════════

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|轻攻击")
	TArray<TSoftClassPtr<UGameplayMontage>> LightAttackClasses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|切手击")
	TArray<TSoftClassPtr<UGameplayMontage>> SpecialAttackClasses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|重攻击")
	TSoftClassPtr<UGameplayMontage> HeavyAttackStartClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|重攻击")
	TSoftClassPtr<UGameplayMontage> HeavyAttackChargeClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|重攻击")
	TSoftClassPtr<UGameplayMontage> HeavyAttackReleaseClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|武学技")
	TArray<TSoftClassPtr<UGameplayMontage>> KongFuAttackClasses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|武学技")
	TSoftClassPtr<UGameplayMontage> SpecialKongFuAttackClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Config|易武技")
	TSoftClassPtr<UGameplayMontage> SwitchWeaponAttackClass;

public:
	// ═══════════════════════════════════════════════════════
	// 运行态实例 — NewObject 实例化后存储于此，供其他类直接访问
	// ═══════════════════════════════════════════════════════

	UPROPERTY(Transient)
	TArray<TObjectPtr<UGameplayMontage>> LightAttackMontages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UGameplayMontage>> SpecialAttackMontages;

	UPROPERTY(Transient)
	TObjectPtr<UGameplayMontage> HeavyAttackStartMontage;

	UPROPERTY(Transient)
	TObjectPtr<UGameplayMontage> HeavyAttackChargeMontage;

	UPROPERTY(Transient)
	TObjectPtr<UGameplayMontage> HeavyAttackReleaseMontage;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UGameplayMontage>> KongFuAttackMontages;

	UPROPERTY(Transient)
	TObjectPtr<UGameplayMontage> SpecialKongFuAttackMontage;

	UPROPERTY(Transient)
	TObjectPtr<UGameplayMontage> SwitchWeaponAttackMontage;

public:
	// ═══════════════════════════════════════════════════════
	// C++ 异步加载 — 加载类 → NewObject 实例化
	// ═══════════════════════════════════════════════════════

	/** 异步加载所有攻击类型的类并实例化 */
	TSharedPtr<struct FStreamableHandle> LoadAllClassesAsync(TFunction<void()> OnLoaded);

	/** 异步加载指定攻击类型的类并实例化 */
	TSharedPtr<struct FStreamableHandle> LoadClassesByTypeAsync(EComboAttackType AttackType, TFunction<void()> OnLoaded);

	/** 同步加载指定攻击类型的类并实例化（阻塞，仅紧急备用） */
	void LoadClassesByTypeSync(EComboAttackType AttackType);

public:
	// ═══════════════════════════════════════════════════════
	// 蓝图查询
	// ═══════════════════════════════════════════════════════

	/** 获取指定攻击类型的已实例化蒙太奇对象数组 */
	UFUNCTION(BlueprintPure, Category="AnimationsSettings")
	TArray<UGameplayMontage*> GetMontagesByType(EComboAttackType AttackType) const;

	/** C++: 复用 OutMontages 内存，避免频繁分配 */
	void GetMontagesByTypeInto(EComboAttackType AttackType, TArray<UGameplayMontage*>& OutMontages) const;

	/**
	 * 检查指定攻击类型是否已全部实例化完毕
	 *
	 * 规则：
	 * - 未配置任何类 → 视为就绪（无内容可加载）
	 * - 已配置 → 实例数量与配置数量一致且全部有效
	 */
	UFUNCTION(BlueprintPure, Category="AnimationsSettings")
	bool IsMontageTypeReady(EComboAttackType AttackType) const;

public:
	// ─────────────────────────────────────────────────────
	// 内部工具（公开供 C++ 调用方按需使用）
	// ─────────────────────────────────────────────────────

	/** 收集指定类型中 已配置但尚未加载 的类软引用路径 */
	void CollectPendingClassPathsByType(EComboAttackType AttackType, TSet<FSoftObjectPath>& OutPaths) const;

	/** 将已加载的类实例化为 UGameplayMontage */
	void InstantiateLoadedClasses(EComboAttackType AttackType);
};
