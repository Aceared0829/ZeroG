// Fill out your copyright notice in the Description page of Project Settings.

#include "DataAsset_ComboOfMontage.h"

#include "GameplayMontage.h"
#include "LogZeroGCombo.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY(LogZeroGCombo);

// ═══════════════════════════════════════════════════════════
// 收集未加载的软类引用路径
// ═══════════════════════════════════════════════════════════

void UDataAsset_ComboOfMontage::CollectPendingClassPathsByType(const EComboAttackType AttackType, TSet<FSoftObjectPath>& OutPaths) const
{
	auto CollectArray = [&OutPaths](const TArray<TSoftClassPtr<UGameplayMontage>>& Classes)
	{
		for (const auto& Ptr : Classes)
		{
			if (!Ptr.IsNull() && !Ptr.IsValid()) // 已配置但尚未加载
			{
				OutPaths.Add(Ptr.ToSoftObjectPath());
			}
		}
	};

	auto CollectSingle = [&OutPaths](const TSoftClassPtr<UGameplayMontage>& Class)
	{
		if (!Class.IsNull() && !Class.IsValid())
		{
			OutPaths.Add(Class.ToSoftObjectPath());
		}
	};

	switch (AttackType)
	{
	case EComboAttackType::LightAttack:
		CollectArray(LightAttackClasses);
		break;
	case EComboAttackType::SpecialAttack:
		CollectArray(SpecialAttackClasses);
		break;
	case EComboAttackType::HeavyAttack:
		CollectSingle(HeavyAttackStartClass);
		break;
	case EComboAttackType::HeavyAttackCharge:
		CollectSingle(HeavyAttackChargeClass);
		break;
	case EComboAttackType::HeavyAttackRelease:
		CollectSingle(HeavyAttackReleaseClass);
		break;
	case EComboAttackType::KongFuAttack:
		CollectArray(KongFuAttackClasses);
		break;
	case EComboAttackType::SpecialKongFuAttack:
		CollectSingle(SpecialKongFuAttackClass);
		break;
	case EComboAttackType::SwitchWeaponAttack:
		CollectSingle(SwitchWeaponAttackClass);
		break;
	default:
		checkNoEntry();
	}
}

// ═══════════════════════════════════════════════════════════
// NewObject 实例化
// ═══════════════════════════════════════════════════════════

void UDataAsset_ComboOfMontage::InstantiateLoadedClasses(const EComboAttackType AttackType)
{
	// 数组类型：先比较配置数与实例数是否一致，不一致则全量重建
	auto InstantiateArray = [this, AttackType](const TArray<TSoftClassPtr<UGameplayMontage>>& Classes, TArray<TObjectPtr<UGameplayMontage>>& OutInstances)
	{
		// 没有类配置 → 清空实例（处理运行时类被清空场景）
		if (Classes.IsEmpty())
		{
			OutInstances.Empty();
			return;
		}

		bool bNeedsRebuild = OutInstances.Num() != Classes.Num();
		if (!bNeedsRebuild)
		{
			for (int32 Index = 0; Index < Classes.Num(); ++Index)
			{
				const TSoftClassPtr<UGameplayMontage>& SoftClass = Classes[Index];
				const TObjectPtr<UGameplayMontage>& Existing = OutInstances[Index];

				if (SoftClass.IsNull())
				{
					if (Existing.Get() != nullptr)
					{
						bNeedsRebuild = true;
						break;
					}
					continue;
				}

				if (UClass* LoadedClass = SoftClass.Get())
				{
					if (Existing.Get() == nullptr || Existing->GetClass() != LoadedClass)
					{
						bNeedsRebuild = true;
						break;
					}
				}
				else
				{
					bNeedsRebuild = true;
					break;
				}
			}
		}

		if (!bNeedsRebuild)
		{
			return;
		}

		// 重建
		OutInstances.Empty(Classes.Num());
		OutInstances.Reserve(Classes.Num());
		for (int32 Index = 0; Index < Classes.Num(); ++Index)
		{
			const TSoftClassPtr<UGameplayMontage>& SoftClass = Classes[Index];
			TObjectPtr<UGameplayMontage> NewMontage = nullptr;

			if (!SoftClass.IsNull())
			{
				if (UClass* LoadedClass = SoftClass.Get())
				{
					NewMontage = NewObject<UGameplayMontage>(this, LoadedClass, NAME_None, RF_Transient);
					if (!NewMontage)
					{
						UE_LOG(LogZeroGCombo, Warning,
							TEXT("[Instantiate] FAILED NewObject for type=%s idx=%d path=%s"),
							*UEnum::GetValueAsString(AttackType), Index, *SoftClass.ToSoftObjectPath().ToString());
					}
					else
					{
						UE_LOG(LogZeroGCombo, Verbose,
							TEXT("[Instantiate] OK type=%s idx=%d class=%s"), *UEnum::GetValueAsString(AttackType), Index, *LoadedClass->GetName());
					}
				}
				else
				{
					UE_LOG(LogZeroGCombo, Warning,
						TEXT("[Instantiate] class NOT loaded type=%s idx=%d path=%s"), *UEnum::GetValueAsString(AttackType), Index, *SoftClass.ToSoftObjectPath().ToString());
				}
			}
			OutInstances.Add(NewMontage); // 保持索引对齐，即使 null 也占位
		}
	};

	// 单值类型
	auto InstantiateSingle = [this, AttackType](const TSoftClassPtr<UGameplayMontage>& SoftClass, TObjectPtr<UGameplayMontage>& OutInstance)
	{
		// 类被清空 → 清空实例
		if (SoftClass.IsNull())
		{
			OutInstance = nullptr;
			return;
		}

		UClass* LoadedClass = SoftClass.Get();
		if (!LoadedClass)
		{
			OutInstance = nullptr;
			UE_LOG(LogZeroGCombo, Warning,
				TEXT("[InstantiateSingle] class NOT loaded type=%s path=%s"), *UEnum::GetValueAsString(AttackType), *SoftClass.ToSoftObjectPath().ToString());
			return;
		}

		// 已有效且类一致 → 跳过
		if (OutInstance.Get() != nullptr && OutInstance->GetClass() == LoadedClass)
		{
			return;
		}

		OutInstance = NewObject<UGameplayMontage>(this, LoadedClass, NAME_None, RF_Transient);
		if (!OutInstance)
		{
			UE_LOG(LogZeroGCombo, Warning,
				TEXT("[InstantiateSingle] FAILED NewObject type=%s path=%s"), *UEnum::GetValueAsString(AttackType), *SoftClass.ToSoftObjectPath().ToString());
		}
		else
		{
			UE_LOG(LogZeroGCombo, Verbose,
				TEXT("[InstantiateSingle] OK type=%s class=%s"), *UEnum::GetValueAsString(AttackType), *LoadedClass->GetName());
		}
	};

	switch (AttackType)
	{
	case EComboAttackType::LightAttack:
		InstantiateArray(LightAttackClasses, LightAttackMontages);
		break;
	case EComboAttackType::SpecialAttack:
		InstantiateArray(SpecialAttackClasses, SpecialAttackMontages);
		break;
	case EComboAttackType::HeavyAttack:
		InstantiateSingle(HeavyAttackStartClass, HeavyAttackStartMontage);
		break;
	case EComboAttackType::HeavyAttackCharge:
		InstantiateSingle(HeavyAttackChargeClass, HeavyAttackChargeMontage);
		break;
	case EComboAttackType::HeavyAttackRelease:
		InstantiateSingle(HeavyAttackReleaseClass, HeavyAttackReleaseMontage);
		break;
	case EComboAttackType::KongFuAttack:
		InstantiateArray(KongFuAttackClasses, KongFuAttackMontages);
		break;
	case EComboAttackType::SpecialKongFuAttack:
		InstantiateSingle(SpecialKongFuAttackClass, SpecialKongFuAttackMontage);
		break;
	case EComboAttackType::SwitchWeaponAttack:
		InstantiateSingle(SwitchWeaponAttackClass, SwitchWeaponAttackMontage);
		break;
	default:
		checkNoEntry();
	}
}

// ═══════════════════════════════════════════════════════════
// 异步 / 同步加载
// ═══════════════════════════════════════════════════════════

/** 对所有攻击类型逐一遍历实例化 */
static void InstantiateAllTypes(UDataAsset_ComboOfMontage* Asset)
{
	if (!Asset)
	{
		return;
	}
	for (uint8 TypeIdx = 0; TypeIdx < static_cast<uint8>(EComboAttackType::Count); ++TypeIdx)
	{
		Asset->InstantiateLoadedClasses(static_cast<EComboAttackType>(TypeIdx));
	}
}

TSharedPtr<FStreamableHandle> UDataAsset_ComboOfMontage::LoadAllClassesAsync(TFunction<void()> OnLoaded)
{
	UE_LOG(LogZeroGCombo, Log, TEXT("[LoadAllAsync] START DataAsset=%s"), *GetName());

	TSet<FSoftObjectPath> PendingPaths;
	for (uint8 TypeIdx = 0; TypeIdx < static_cast<uint8>(EComboAttackType::Count); ++TypeIdx)
	{
		CollectPendingClassPathsByType(static_cast<EComboAttackType>(TypeIdx), PendingPaths);
	}

	if (PendingPaths.IsEmpty())
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[LoadAllAsync] all classes already loaded — instantiate now. DataAsset=%s"), *GetName());
		InstantiateAllTypes(this);
		if (OnLoaded)
		{
			OnLoaded();
		}
		return nullptr;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[LoadAllAsync] async loading %d BP classes... DataAsset=%s"), PendingPaths.Num(), *GetName());

	TArray<FSoftObjectPath> PendingArray;
	PendingArray.Reserve(PendingPaths.Num());
	for (const FSoftObjectPath& Path : PendingPaths)
	{
		PendingArray.Add(Path);
	}
	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UDataAsset_ComboOfMontage> WeakThis(this);

	return Streamable.RequestAsyncLoad(PendingArray, [WeakThis, OnLoaded = MoveTemp(OnLoaded)]()
	{
		if (UDataAsset_ComboOfMontage* This = WeakThis.Get())
		{
			UE_LOG(LogZeroGCombo, Log, TEXT("[LoadAllAsync] COMPLETE — instantiating. DataAsset=%s"), *This->GetName());
			InstantiateAllTypes(This);
		}
		else
		{
			UE_LOG(LogZeroGCombo, Warning, TEXT("[LoadAllAsync] COMPLETE but DataAsset already destroyed!"));
		}
		if (OnLoaded)
		{
			OnLoaded();
		}
	});
}

TSharedPtr<FStreamableHandle> UDataAsset_ComboOfMontage::LoadClassesByTypeAsync(const EComboAttackType AttackType, TFunction<void()> OnLoaded)
{
	TSet<FSoftObjectPath> PendingPaths;
	CollectPendingClassPathsByType(AttackType, PendingPaths);

	if (PendingPaths.IsEmpty())
	{
		InstantiateLoadedClasses(AttackType);
		if (OnLoaded)
		{
			OnLoaded();
		}
		return nullptr;
	}

	TArray<FSoftObjectPath> PendingArray;
	PendingArray.Reserve(PendingPaths.Num());
	for (const FSoftObjectPath& Path : PendingPaths)
	{
		PendingArray.Add(Path);
	}
	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UDataAsset_ComboOfMontage> WeakThis(this);

	return Streamable.RequestAsyncLoad(PendingArray, [WeakThis, AttackType, OnLoaded = MoveTemp(OnLoaded)]()
	{
		if (UDataAsset_ComboOfMontage* This = WeakThis.Get())
		{
			This->InstantiateLoadedClasses(AttackType);
		}

		if (OnLoaded)
		{
			OnLoaded();
		}
	});
}

void UDataAsset_ComboOfMontage::LoadClassesByTypeSync(const EComboAttackType AttackType)
{
	TSet<FSoftObjectPath> PendingPaths;
	CollectPendingClassPathsByType(AttackType, PendingPaths);

	if (!PendingPaths.IsEmpty())
	{
		TArray<FSoftObjectPath> PendingArray;
		PendingArray.Reserve(PendingPaths.Num());
		for (const FSoftObjectPath& Path : PendingPaths)
		{
			PendingArray.Add(Path);
		}
		FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
		Streamable.RequestSyncLoad(PendingArray);
	}

	InstantiateLoadedClasses(AttackType);
}

// ═══════════════════════════════════════════════════════════
// 查询接口
// ═══════════════════════════════════════════════════════════

TArray<UGameplayMontage*> UDataAsset_ComboOfMontage::GetMontagesByType(const EComboAttackType AttackType) const
{
	TArray<UGameplayMontage*> Result;

	GetMontagesByTypeInto(AttackType, Result);

	return Result;
}

void UDataAsset_ComboOfMontage::GetMontagesByTypeInto(const EComboAttackType AttackType, TArray<UGameplayMontage*>& OutMontages) const
{
	OutMontages.Reset();

	switch (AttackType)
	{
	case EComboAttackType::LightAttack:
		OutMontages.Reserve(LightAttackMontages.Num());
		for (const auto& Ptr : LightAttackMontages) { if (Ptr) OutMontages.Add(Ptr.Get()); }
		break;
	case EComboAttackType::SpecialAttack:
		OutMontages.Reserve(SpecialAttackMontages.Num());
		for (const auto& Ptr : SpecialAttackMontages) { if (Ptr) OutMontages.Add(Ptr.Get()); }
		break;
	case EComboAttackType::HeavyAttack:
		if (HeavyAttackStartMontage) OutMontages.Add(HeavyAttackStartMontage.Get());
		break;
	case EComboAttackType::HeavyAttackCharge:
		if (HeavyAttackChargeMontage) OutMontages.Add(HeavyAttackChargeMontage.Get());
		break;
	case EComboAttackType::HeavyAttackRelease:
		if (HeavyAttackReleaseMontage) OutMontages.Add(HeavyAttackReleaseMontage.Get());
		break;
	case EComboAttackType::KongFuAttack:
		OutMontages.Reserve(KongFuAttackMontages.Num());
		for (const auto& Ptr : KongFuAttackMontages) { if (Ptr) OutMontages.Add(Ptr.Get()); }
		break;
	case EComboAttackType::SpecialKongFuAttack:
		if (SpecialKongFuAttackMontage) OutMontages.Add(SpecialKongFuAttackMontage.Get());
		break;
	case EComboAttackType::SwitchWeaponAttack:
		if (SwitchWeaponAttackMontage) OutMontages.Add(SwitchWeaponAttackMontage.Get());
		break;
	default:
		checkNoEntry();
	}
}

bool UDataAsset_ComboOfMontage::IsMontageTypeReady(const EComboAttackType AttackType) const
{
	// 检查单段类型
	auto CheckSingle = [](const TSoftClassPtr<UGameplayMontage>& Class, const TObjectPtr<UGameplayMontage>& Instance) -> bool
	{
		// 未配置类 → 视为就绪（无内容需加载）
		if (Class.IsNull())
		{
			return true;
		}
		// 已配置 → 必须有有效实例（TObjectPtr.Get() != nullptr 替代 IsValid 防 linter 误报）
		return Instance.Get() != nullptr;
	};

	// 检查数组类型
	auto CheckArray = [](const TArray<TSoftClassPtr<UGameplayMontage>>& Classes, const TArray<TObjectPtr<UGameplayMontage>>& Instances) -> bool
	{
		// 未配置任何类 → 视为就绪
		if (Classes.IsEmpty())
		{
			return true;
		}
		// 实例数量必须与配置数量一致
		if (Instances.Num() != Classes.Num())
		{
			return false;
		}
		// 所有实例必须有效
		for (const auto& Ptr : Instances)
		{
			if (Ptr.Get() == nullptr)
			{
				return false;
			}
		}
		return true;
	};

	switch (AttackType)
	{
	case EComboAttackType::LightAttack:
		return CheckArray(LightAttackClasses, LightAttackMontages);
	case EComboAttackType::SpecialAttack:
		return CheckArray(SpecialAttackClasses, SpecialAttackMontages);
	case EComboAttackType::HeavyAttack:
		return CheckSingle(HeavyAttackStartClass, HeavyAttackStartMontage);
	case EComboAttackType::HeavyAttackCharge:
		return CheckSingle(HeavyAttackChargeClass, HeavyAttackChargeMontage);
	case EComboAttackType::HeavyAttackRelease:
		return CheckSingle(HeavyAttackReleaseClass, HeavyAttackReleaseMontage);
	case EComboAttackType::KongFuAttack:
		return CheckArray(KongFuAttackClasses, KongFuAttackMontages);
	case EComboAttackType::SpecialKongFuAttack:
		return CheckSingle(SpecialKongFuAttackClass, SpecialKongFuAttackMontage);
	case EComboAttackType::SwitchWeaponAttack:
		return CheckSingle(SwitchWeaponAttackClass, SwitchWeaponAttackMontage);
	default:
		return false;
	}
}
