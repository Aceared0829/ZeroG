// Fill out your copyright notice in the Description page of Project Settings.


#include "DataAsset_BossAttack.h"

#include "Animation/AnimMontage.h"

#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBossAttackDataAsset, Log, All);


FMontagePlayDataOfSoftRef UDataAsset_BossAttack::GetRandomBossAttackMontagePlayData() const
{
	if (BossAttackMontagesInfo.IsEmpty())
	{
		UE_LOG(LogBossAttackDataAsset, Warning, TEXT("BossAttackMontages is empty on data asset: %s"), *GetNameSafe(this));
		return FMontagePlayDataOfSoftRef();
	}

	const FMontagePlayDataOfSoftRef* SelectedMontageData = nullptr;
	int32 SeenValidCount = 0;

	for (const auto& AttackMontagesInfo : BossAttackMontagesInfo)
	{
		if (AttackMontagesInfo.MontageToPlay.IsNull())
		{
			continue;
		}

		++SeenValidCount;
		// Reservoir sampling: keep each valid montage with probability 1 / SeenValidCount.
		if (FMath::RandHelper(SeenValidCount) == 0)
		{
			SelectedMontageData = &AttackMontagesInfo;
		}
	}

	if (SelectedMontageData == nullptr)
	{
		UE_LOG(LogBossAttackDataAsset, Warning, TEXT("No valid montage soft reference found in data asset: %s"), *GetNameSafe(this));
		return FMontagePlayDataOfSoftRef();
	}

	return *SelectedMontageData;
}

void UDataAsset_BossAttack::PostLoad()
{
	Super::PostLoad();

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_NeedPostLoad))
	{
		// ★ 延迟到下一 Tick：避免 PostLoad 在关卡加载关键路径上同步收集大量动画路径
		// PostLoad 是反序列化钩子，此处任何超过 16ms 的操作都会直接表现为关卡加载卡顿
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
		{
			LoadAllMontages();
			return false; // single-shot
		}));
	}
}

void UDataAsset_BossAttack::BeginDestroy()
{
	if (MontageLoadHandle.IsValid() && !MontageLoadHandle->HasLoadCompleted())
	{
		MontageLoadHandle->CancelHandle();
	}

	MontageLoadHandle.Reset();
	Super::BeginDestroy();
}

void UDataAsset_BossAttack::LoadAllMontages()
{
	if (bMontagesLoadCompleted)
	{
		return;
	}

	if (bMontagesLoadRequested && MontageLoadHandle.IsValid() && !MontageLoadHandle->HasLoadCompleted())
	{
		return;
	}

	TArray<FSoftObjectPath> MontagePaths;
	MontagePaths.Reserve(BossAttackMontagesInfo.Num());

	TSet<FSoftObjectPath> SeenPaths;
	SeenPaths.Reserve(BossAttackMontagesInfo.Num());

	for (const FMontagePlayDataOfSoftRef& MontagesInfo : BossAttackMontagesInfo)
	{
		const TSoftObjectPtr<UAnimMontage>& MontagePtr = MontagesInfo.MontageToPlay;
		if (MontagePtr.IsNull())
		{
			continue;
		}

		const FSoftObjectPath MontagePath = MontagePtr.ToSoftObjectPath();
		if (!MontagePath.IsValid())
		{
			continue;
		}

		if (!SeenPaths.Contains(MontagePath))
		{
			SeenPaths.Add(MontagePath);
			MontagePaths.Emplace(MontagePath);
		}
	}

	if (MontagePaths.IsEmpty())
	{
		bMontagesLoadCompleted = true;
		UE_LOG(LogBossAttackDataAsset, Verbose, TEXT("No valid montage path to preload for data asset: %s"), *GetNameSafe(this));
		return;
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	MontageLoadHandle = Streamable.RequestAsyncLoad(MontagePaths, FStreamableDelegate::CreateUObject(this, &UDataAsset_BossAttack::OnMontagesLoaded));
	bMontagesLoadRequested = MontageLoadHandle.IsValid();

	if (!bMontagesLoadRequested)
	{
		UE_LOG(LogBossAttackDataAsset, Warning, TEXT("Failed to request async montage preload for data asset: %s"), *GetNameSafe(this));
	}
}

void UDataAsset_BossAttack::OnMontagesLoaded()
{
	bMontagesLoadCompleted = true;
	bMontagesLoadRequested = false;
	MontageLoadHandle.Reset();

	UE_LOG(LogBossAttackDataAsset, Verbose, TEXT("Boss attack montages preloaded for data asset: %s"), *GetNameSafe(this));
}
