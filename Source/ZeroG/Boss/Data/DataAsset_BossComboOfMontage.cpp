// Fill out your copyright notice in the Description page of Project Settings.

#include "DataAsset_BossComboOfMontage.h"

#include "ZeroG/Gameplay/Data/GameplayMontage.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBossComboDataAsset, Log, All);

// ═══════════════════════════════════════════════════════════
// 收集未加载的软类引用路径
// ═══════════════════════════════════════════════════════════

void UDataAsset_BossComboOfMontage::CollectPendingClassPaths(TSet<FSoftObjectPath>& OutPaths) const
{
	for (const TSoftClassPtr<UGameplayMontage>& SoftClass : BossAttackClasses)
	{
		if (!SoftClass.IsNull() && !SoftClass.IsValid())
		{
			OutPaths.Add(SoftClass.ToSoftObjectPath());
		}
	}
}

// ═══════════════════════════════════════════════════════════
// NewObject 实例化
// ═══════════════════════════════════════════════════════════

void UDataAsset_BossComboOfMontage::InstantiateLoadedClasses()
{
	// 没有配置 → 清空实例
	if (BossAttackClasses.IsEmpty())
	{
		BossAttackMontages.Empty();
		return;
	}

	// 比较配置数与实例数 → 决定是否重建
	bool bNeedsRebuild = BossAttackMontages.Num() != BossAttackClasses.Num();
	if (!bNeedsRebuild)
	{
		for (int32 Index = 0; Index < BossAttackClasses.Num(); ++Index)
		{
			const TSoftClassPtr<UGameplayMontage>& SoftClass = BossAttackClasses[Index];
			const TObjectPtr<UGameplayMontage>& Existing = BossAttackMontages[Index];

			if (SoftClass.IsNull())
			{
				if (Existing.Get() != nullptr)
				{
					bNeedsRebuild = true;
					break;
				}
				continue;
			}

			UClass* LoadedClass = SoftClass.Get();
			if (!LoadedClass || Existing.Get() == nullptr || Existing->GetClass() != LoadedClass)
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

	// 全量重建
	BossAttackMontages.Empty(BossAttackClasses.Num());
	BossAttackMontages.Reserve(BossAttackClasses.Num());

	for (int32 Index = 0; Index < BossAttackClasses.Num(); ++Index)
	{
		const TSoftClassPtr<UGameplayMontage>& SoftClass = BossAttackClasses[Index];
		TObjectPtr<UGameplayMontage> NewMontage = nullptr;

		if (!SoftClass.IsNull())
		{
			if (UClass* LoadedClass = SoftClass.Get())
			{
				NewMontage = NewObject<UGameplayMontage>(this, LoadedClass);
				if (!NewMontage)
				{
					UE_LOG(LogBossComboDataAsset, Warning,
						TEXT("[Instantiate] FAILED NewObject idx=%d path=%s"),
						Index, *SoftClass.ToSoftObjectPath().ToString());
				}
				else
				{
					UE_LOG(LogBossComboDataAsset, Verbose,
						TEXT("[Instantiate] OK idx=%d class=%s"), Index, *LoadedClass->GetName());
				}
			}
			else
			{
				UE_LOG(LogBossComboDataAsset, Warning,
					TEXT("[Instantiate] class NOT loaded idx=%d path=%s"),
					Index, *SoftClass.ToSoftObjectPath().ToString());
			}
		}

		BossAttackMontages.Add(NewMontage);
	}
}

// ═══════════════════════════════════════════════════════════
// 异步加载
// ═══════════════════════════════════════════════════════════

TSharedPtr<FStreamableHandle> UDataAsset_BossComboOfMontage::LoadAllClassesAsync(TFunction<void()> OnLoaded)
{
	UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllAsync] START DataAsset=%s"), *GetName());

	TSet<FSoftObjectPath> PendingPaths;
	CollectPendingClassPaths(PendingPaths);

	if (PendingPaths.IsEmpty())
	{
		UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllAsync] all classes already loaded — instantiate now. DataAsset=%s"), *GetName());
		InstantiateLoadedClasses();
		if (OnLoaded)
		{
			OnLoaded();
		}
		return nullptr;
	}

	UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllAsync] async loading %d BP classes... DataAsset=%s"), PendingPaths.Num(), *GetName());

	TArray<FSoftObjectPath> PendingArray;
	PendingArray.Reserve(PendingPaths.Num());
	for (const FSoftObjectPath& Path : PendingPaths)
	{
		PendingArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UDataAsset_BossComboOfMontage> WeakThis(this);

	return Streamable.RequestAsyncLoad(PendingArray, [WeakThis, OnLoaded = MoveTemp(OnLoaded)]()
	{
		if (UDataAsset_BossComboOfMontage* This = WeakThis.Get())
		{
			UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllAsync] COMPLETE — instantiating. DataAsset=%s"), *This->GetName());
			This->InstantiateLoadedClasses();
		}
		else
		{
			UE_LOG(LogBossComboDataAsset, Warning, TEXT("[LoadAllAsync] COMPLETE but DataAsset already destroyed!"));
		}
		if (OnLoaded)
		{
			OnLoaded();
		}
	});
}

void UDataAsset_BossComboOfMontage::LoadAllClassesSync()
{
	UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllSync] START DataAsset=%s"), *GetName());

	TSet<FSoftObjectPath> PendingPaths;
	CollectPendingClassPaths(PendingPaths);

	if (PendingPaths.IsEmpty())
	{
		UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllSync] all classes already loaded — instantiate now"));
		InstantiateLoadedClasses();
		return;
	}

	UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllSync] sync loading %d BP classes..."), PendingPaths.Num());

	TArray<FSoftObjectPath> PendingArray;
	PendingArray.Reserve(PendingPaths.Num());
	for (const FSoftObjectPath& Path : PendingPaths)
	{
		PendingArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	Streamable.RequestSyncLoad(PendingArray);

	InstantiateLoadedClasses();

	UE_LOG(LogBossComboDataAsset, Log, TEXT("[LoadAllSync] DONE — %d montages instantiated"), BossAttackMontages.Num());
}

// ═══════════════════════════════════════════════════════════
// 查询接口
// ═══════════════════════════════════════════════════════════

UGameplayMontage* UDataAsset_BossComboOfMontage::GetRandomBossAttackMontage() const
{
	if (BossAttackMontages.IsEmpty())
	{
		UE_LOG(LogBossComboDataAsset, Warning, TEXT("[GetRandom] BossAttackMontages is empty on DataAsset=%s"), *GetNameSafe(this));
		return nullptr;
	}

	UGameplayMontage* SelectedMontage = nullptr;
	int32 SeenValidCount = 0;

	for (const TObjectPtr<UGameplayMontage>& Montage : BossAttackMontages)
	{
		if (!Montage)
		{
			continue;
		}

		++SeenValidCount;
		// Reservoir Sampling: 每个有效元素以 1/N 概率被选中
		if (FMath::RandHelper(SeenValidCount) == 0)
		{
			SelectedMontage = Montage.Get();
		}
	}

	if (!SelectedMontage)
	{
		UE_LOG(LogBossComboDataAsset, Warning, TEXT("[GetRandom] No valid montage found in DataAsset=%s"), *GetNameSafe(this));
	}

	return SelectedMontage;
}

bool UDataAsset_BossComboOfMontage::IsAllMontagesReady() const
{
	if (BossAttackClasses.IsEmpty())
	{
		return true; // 无配置 → 视为就绪
	}

	if (BossAttackMontages.Num() != BossAttackClasses.Num())
	{
		return false;
	}

	for (const TObjectPtr<UGameplayMontage>& Montage : BossAttackMontages)
	{
		if (Montage.Get() == nullptr)
		{
			return false;
		}
	}

	return true;
}
