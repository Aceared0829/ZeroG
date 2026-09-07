// Fill out your copyright notice in the Description page of Project Settings.


#include "ComboComponent.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"

#include "Async/ParallelFor.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"

#include "Interfaces/Steam/SteamEndpoint.h"

#include "Kismet/KismetSystemLibrary.h"
#include "Net/UnrealNetwork.h"
#include "ZeroG/Gameplay/Data/DataAsset_ComboOfMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"

#include "Animation/AnimMontage.h"


// Sets default values for this component's properties

UComboComponent::UComboComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}

// Called when the game starts
void UComboComponent::BeginPlay()
{
	Super::BeginPlay();

	BeginPlayTimestamp = FPlatformTime::Seconds();
	UE_LOG(LogZeroGCombo, Log, TEXT("[Timeline] T=%.0fms  BeginPlay"), 0.0);

	BuildAttackMontageLookup();
	LoadDodgeMontageDataAsset();
	PreLoadComboAssetClasses();
}


// Called every frame
void UComboComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bShowPreloadDebugHUD)
	{
		DrawPreloadDebugHUD();
	}
}

void UComboComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UComboComponent, LightAttackCount);
	DOREPLIFETIME(UComboComponent, SpecialAttackCount);
	DOREPLIFETIME(UComboComponent, bIsLightAttackContinuous);
	DOREPLIFETIME(UComboComponent, bIsSpecialAttackContinuous);
}

void UComboComponent::UpdateAttackMontage(const FGameplayTag& NewKongFuGameplayTag)
{
	if (!NewKongFuGameplayTag.IsValid())
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[UpdateAttackMontage] invalid tag"));
		return;
	}

	// ★ O(1) 查找替代线性遍历
	if (UDataAsset_ComboOfMontage* Asset = AttackMontageLookupMap.FindRef(NewKongFuGameplayTag))
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[UpdateAttackMontage] matched tag=%s, DataAsset=%s"), *NewKongFuGameplayTag.ToString(), *Asset->GetName());
		ResolveComboCacheFromAsset(Asset);
	}
	else
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[UpdateAttackMontage] NO match for tag=%s"), *NewKongFuGameplayTag.ToString());
	}
}

void UComboComponent::LoadDodgeMontageDataAsset()
{
    // 1) 软引用未配置：直接返回，避免误用 Get()
    if (DodgeMontageDataAsset.IsNull())
    {
        UE_LOG(LogZeroGCombo, Warning, TEXT("DodgeMontageDataAsset is NULL (not set)."));
        return;
    }

    // 2) 已经加载：直接用
    if (DodgeMontageDataAsset.IsValid())
    {
        LoadDodgeMontage();
        return;
    }

    // 3) 已配置但未加载：异步加载
    FStreamableManager& StreamableManager = UAssetManager::GetStreamableManager();
    const FSoftObjectPath AssetPath = DodgeMontageDataAsset.ToSoftObjectPath();

    StreamableManager.RequestAsyncLoad(
        AssetPath,
        FStreamableDelegate::CreateUObject(this, &UComboComponent::LoadDodgeMontage)
    );
}

void UComboComponent::LoadDodgeMontage()
{
    // 异步回调触发时，检查对象是否已解析
    UDataAsset_DodgeManager* LoadedDodgeMontageDataAsset = DodgeMontageDataAsset.Get();
    if (!LoadedDodgeMontageDataAsset)
    {
        UE_LOG(LogZeroGCombo, Warning, TEXT("[LoadDodgeMontage] async load not yet complete, skip retry"));
        return;
    }

    // 后续逻辑不变：收集蒙太奇软引用并异步加载，然后 OnMontageLoaded 里复制 DodgeMontageInfo
    TArray<FSoftObjectPath> MontageDataAssetPaths;
    for (const auto& [DodgeType, MontageInfoBase] : LoadedDodgeMontageDataAsset->DodgeMontageInfo.MontageInfoMap)
    {
        for (const auto& [Direction, MontageArray] : MontageInfoBase.DirectionMontageMap)
        {
            for (const TSoftObjectPtr<UAnimMontage>& MontageSoftPtr : MontageArray.MontageArray)
            {
                // 这里同样修正：只要不是 Null（配置了路径）就加入加载队列
                if (!MontageSoftPtr.IsNull())
                {
                    MontageDataAssetPaths.Add(MontageSoftPtr.ToSoftObjectPath());
                }
            }
        }
    }

    if (MontageDataAssetPaths.Num() > 0)
    {
        FStreamableManager& StreamableManager = UAssetManager::GetStreamableManager();
        // ★ 独立 handle：不再与 Combo 共用，防止被 PreLoadAnimPaths 覆盖导致 Dodge 动画被 GC 回收
        CachedDodgeStreamableHandle = StreamableManager.RequestAsyncLoad(
            MontageDataAssetPaths,
            FStreamableDelegate::CreateUObject(this, &UComboComponent::OnMontageLoaded)
        );
    }
    else
    {
        OnMontageLoaded();
    }
}


void UComboComponent::OnMontageLoaded()
{
	const double Elapsed = (FPlatformTime::Seconds() - BeginPlayTimestamp) * 1000.0;

	UDataAsset_DodgeManager* LoadedAsset = DodgeMontageDataAsset.Get();
	if (!LoadedAsset)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[OnMontageLoaded] DodgeMontageDataAsset missing."));
		return;
	}
	//将加载完成的蒙太奇资源存储到DodgeMontageInfo中，以便后续使用
	DodgeMontageInfo = LoadedAsset->DodgeMontageInfo;
 
	// 这里所有蒙太奇资源都已加载，可以安全地通过 Get() 访问
	UE_LOG(LogZeroGCombo, Log, TEXT("[Timeline] T=%.0fms  Dodge READY"), Elapsed);
}

void UComboComponent::PreLoadComboAssetClasses()
{
	int32 ValidCount = 0;
	for (const auto& Pair : AttackMontageDataAssets)
		if (Pair.MontageDataAsset) ++ValidCount;

	UE_LOG(LogZeroGCombo, Log, TEXT("[ComboComponent::PreLoad] BEGIN — %d DataAsset(s)"), ValidCount);

	if (ValidCount == 0)
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[ComboComponent::PreLoad] END — nothing to preload"));
		return;
	}

	TSharedPtr<int32> PendingCount = MakeShared<int32>(ValidCount);
	// ★ 并行优化：边收集边累积动画路径，每个 DataAsset 完成时立即提取其动画引用
	TSharedPtr<TSet<FSoftObjectPath>> AccumulatedAnimPaths = MakeShared<TSet<FSoftObjectPath>>();
	TWeakObjectPtr<UComboComponent> WeakThis(this);

	for (const FComboMontagePair& Pair : AttackMontageDataAssets)
	{
		if (!Pair.MontageDataAsset)
		{
			UE_LOG(LogZeroGCombo, Warning, TEXT("[ComboComponent::PreLoad] SKIP null DataAsset for tag=%s"), *Pair.KongFuTypeTag.ToString());
			continue;
		}

		FGameplayTag Tag = Pair.KongFuTypeTag;
		FString AssetName = Pair.MontageDataAsset->GetName();
		UDataAsset_ComboOfMontage* Asset = Pair.MontageDataAsset;
		UE_LOG(LogZeroGCombo, Log, TEXT("[ComboComponent::PreLoad] loading DataAsset=%s tag=%s"), *AssetName, *Tag.ToString());

		Asset->LoadAllClassesAsync([WeakThis, PendingCount, Tag, AssetName, Asset, AccumulatedAnimPaths]()
		{
			UE_LOG(LogZeroGCombo, Log, TEXT("[ComboComponent::PreLoad] DONE DataAsset=%s tag=%s"), *AssetName, *Tag.ToString());

			// ★ 趁热打铁：BP 类刚加载完，立刻从该 DataAsset 收集动画路径
			// 不等待其他 DataAsset，每个独立推进
			for (uint8 TypeIdx = 0; TypeIdx < static_cast<uint8>(EComboAttackType::Count); ++TypeIdx)
			{
				TArray<UGameplayMontage*> Montages;
				Asset->GetMontagesByTypeInto(static_cast<EComboAttackType>(TypeIdx), Montages);
				for (const UGameplayMontage* M : Montages)
				{
					if (M && !M->MontagePlayData.MontageToPlay.IsNull() && !M->MontagePlayData.MontageToPlay.IsValid())
					{
						AccumulatedAnimPaths->Add(M->MontagePlayData.MontageToPlay.ToSoftObjectPath());
					}
				}
			}

			(*PendingCount)--;
			if (*PendingCount <= 0)
			{
				if (UComboComponent* This = WeakThis.Get())
				{
					const double Elapsed = (FPlatformTime::Seconds() - This->BeginPlayTimestamp) * 1000.0;
					UE_LOG(LogZeroGCombo, Log, TEXT("[Timeline] T=%.0fms  ALL DataAssets ready — bulk preloading %d animations"), Elapsed, AccumulatedAnimPaths->Num());
					This->PreLoadAnimPaths(*AccumulatedAnimPaths);
				}
			}
		});
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[ComboComponent::PreLoad] END — %d async loads dispatched (progressive collect)"), ValidCount);
}

void UComboComponent::PreLoadAnimPaths(const TSet<FSoftObjectPath>& AnimPaths)
{
	if (AnimPaths.IsEmpty())
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAnimPaths] all already loaded — nothing to do"));
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAnimPaths] BEGIN — async loading %d animation(s)"), AnimPaths.Num());

	TArray<FSoftObjectPath> PathArray;
	PathArray.Reserve(AnimPaths.Num());
	for (const FSoftObjectPath& Path : AnimPaths)
	{
		PathArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UComboComponent> WeakThis(this);
	CachedComboStreamableHandle = Streamable.RequestAsyncLoad(PathArray, [WeakThis, Count = PathArray.Num()]()
	{
		if (UComboComponent* This = WeakThis.Get())
		{
			const double Elapsed = (FPlatformTime::Seconds() - This->BeginPlayTimestamp) * 1000.0;
			UE_LOG(LogZeroGCombo, Log, TEXT("[Timeline] T=%.0fms  Combo Animation READY (%d animations)"), Elapsed, Count);
		}
	});
}

void UComboComponent::ResolveComboCacheFromAsset(UDataAsset_ComboOfMontage* Asset)
{
	if (!Asset) return;

	UE_LOG(LogZeroGCombo, Log, TEXT("[ResolveCache] populating from DataAsset=%s"), *Asset->GetName());

	auto ResolveArray = [Asset](EComboAttackType Type, TArray<TObjectPtr<UGameplayMontage>>& Out)
	{
		Out.Empty();
		TArray<UGameplayMontage*> Temp;
		Asset->GetMontagesByTypeInto(Type, Temp);
		Out.Reserve(Temp.Num());
		for (UGameplayMontage* M : Temp)
		{
			Out.Add(M);
		}
		UE_LOG(LogZeroGCombo, Log, TEXT("[ResolveCache]   %s = %d montages"), *UEnum::GetValueAsString(Type), Out.Num());
	};

	auto ResolveSingle = [Asset](EComboAttackType Type, TObjectPtr<UGameplayMontage>& Out)
	{
		TArray<UGameplayMontage*> Temp;
		Asset->GetMontagesByTypeInto(Type, Temp);
		Out = (Temp.Num() > 0) ? Temp[0] : nullptr;
		UE_LOG(LogZeroGCombo, Log, TEXT("[ResolveCache]   %s = %s"), *UEnum::GetValueAsString(Type), Out ? *Out->GetName() : TEXT("NULL"));
	};

	ResolveArray(EComboAttackType::LightAttack,         LightAttackMontagesCurrentToPlay);
	ResolveArray(EComboAttackType::SpecialAttack,       SpecialAttackMontagesCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttack,        HeavyAttackStartMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttackCharge,  HeavyAttackChargeMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttackRelease, HeavyAttackReleaseMontageCurrentToPlay);
	ResolveArray(EComboAttackType::KongFuAttack,        KongFuAttackMontagesCurrentToPlay);
	ResolveSingle(EComboAttackType::SpecialKongFuAttack, SpecialKongFuAttackMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::SwitchWeaponAttack, SwitchWeaponAttackMontageCurrentToPlay);

	UE_LOG(LogZeroGCombo, Log, TEXT("[ResolveCache] DONE"));

	PreLoadAnimationAssets();
}

void UComboComponent::PreLoadAllAnimationsFromAllAssets()
{
	// ★ 预收集 DataAsset 指针（GameThread 安全访问）
	TArray<UDataAsset_ComboOfMontage*> Assets;
	Assets.Reserve(AttackMontageDataAssets.Num());
	for (const FComboMontagePair& Pair : AttackMontageDataAssets)
	{
		if (Pair.MontageDataAsset)
		{
			Assets.Add(Pair.MontageDataAsset);
		}
	}

	if (Assets.IsEmpty())
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAllAnims] no DataAssets — nothing to do"));
		return;
	}

	// ★ ParallelFor 并行收集动画路径 — 每个 DataAsset 独立，无竞争 ★
	FCriticalSection PathLock;
	TSet<FSoftObjectPath> AnimPaths;

	ParallelFor(Assets.Num(), [&](int32 Index)
	{
		UDataAsset_ComboOfMontage* DataAsset = Assets[Index];
		TArray<FSoftObjectPath> LocalPaths;

		for (uint8 TypeIdx = 0; TypeIdx < static_cast<uint8>(EComboAttackType::Count); ++TypeIdx)
		{
			TArray<UGameplayMontage*> Montages;
			DataAsset->GetMontagesByTypeInto(static_cast<EComboAttackType>(TypeIdx), Montages);
			for (const UGameplayMontage* M : Montages)
			{
				if (M && !M->MontagePlayData.MontageToPlay.IsNull() && !M->MontagePlayData.MontageToPlay.IsValid())
				{
					LocalPaths.Add(M->MontagePlayData.MontageToPlay.ToSoftObjectPath());
				}
			}
		}

		// 临界区：合并到共享集合
		FScopeLock Lock(&PathLock);
		AnimPaths.Append(MoveTemp(LocalPaths));
	});

	if (AnimPaths.IsEmpty())
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAllAnims] all animations already loaded — nothing to do"));
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAllAnims] BEGIN — async loading %d animation(s) from all DataAssets"), AnimPaths.Num());

	TArray<FSoftObjectPath> PathArray;
	PathArray.Reserve(AnimPaths.Num());
	for (const FSoftObjectPath& Path : AnimPaths)
	{
		PathArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UComboComponent> WeakThis(this);
	CachedComboStreamableHandle = Streamable.RequestAsyncLoad(PathArray, [WeakThis, Count = PathArray.Num()]()
	{
		if (WeakThis.IsValid())
		{
			UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAllAnims] DONE — %d animation(s) loaded"), Count);
		}
	});
}

void UComboComponent::PreLoadAnimationAssets()
{
	TSet<FSoftObjectPath> AnimPaths;

	auto CollectFromArray = [&AnimPaths](const TArray<TObjectPtr<UGameplayMontage>>& Montages)
	{
		for (const auto& M : Montages)
		{
			if (M && !M->MontagePlayData.MontageToPlay.IsNull() && !M->MontagePlayData.MontageToPlay.IsValid())
			{
				AnimPaths.Add(M->MontagePlayData.MontageToPlay.ToSoftObjectPath());
			}
		}
	};

	auto CollectFromSingle = [&AnimPaths](const TObjectPtr<UGameplayMontage>& M)
	{
		if (M && !M->MontagePlayData.MontageToPlay.IsNull() && !M->MontagePlayData.MontageToPlay.IsValid())
		{
			AnimPaths.Add(M->MontagePlayData.MontageToPlay.ToSoftObjectPath());
		}
	};

	CollectFromArray(LightAttackMontagesCurrentToPlay);
	CollectFromArray(SpecialAttackMontagesCurrentToPlay);
	CollectFromSingle(HeavyAttackStartMontageCurrentToPlay);
	CollectFromSingle(HeavyAttackChargeMontageCurrentToPlay);
	CollectFromSingle(HeavyAttackReleaseMontageCurrentToPlay);
	CollectFromArray(KongFuAttackMontagesCurrentToPlay);
	CollectFromSingle(SpecialKongFuAttackMontageCurrentToPlay);
	CollectFromSingle(SwitchWeaponAttackMontageCurrentToPlay);

	if (AnimPaths.IsEmpty())
	{
		UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAnims] all already loaded — nothing to do"));
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAnims] async loading %d animation(s)..."), AnimPaths.Num());

	TArray<FSoftObjectPath> PathArray;
	PathArray.Reserve(AnimPaths.Num());
	for (const FSoftObjectPath& Path : AnimPaths)
	{
		PathArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UComboComponent> WeakThis(this);
	CachedComboStreamableHandle = Streamable.RequestAsyncLoad(PathArray, [WeakThis, Count = PathArray.Num()]()
	{
		if (WeakThis.IsValid())
		{
			UE_LOG(LogZeroGCombo, Log, TEXT("[PreLoadAnims] DONE — %d animation(s) loaded"), Count);
		}
	});
}

void UComboComponent::DrawPreloadDebugHUD()
{
	if (!GEngine) return;

	const double Now = FPlatformTime::Seconds();
	const double Elapsed = (Now - BeginPlayTimestamp) * 1000.0;

	// 状态判定
	const bool bDodgeReady = DodgeMontageDataAsset.IsValid() && DodgeMontageInfo.MontageInfoMap.Num() > 0;
	const bool bComboBPReady  = (AttackMontageDataAssets.Num() > 0); // DataAsset 硬引用，关卡加载时已就绪
	const bool bComboAnimLoading = CachedComboStreamableHandle.IsValid() && !CachedComboStreamableHandle->HasLoadCompleted();
	const bool bComboAnimReady = !bComboAnimLoading;

	FString Status = FString::Printf(TEXT("[Preload Status  T=%.0fms]"), Elapsed);
	Status += FString::Printf(TEXT("\n  Dodge      : %s"), bDodgeReady ? TEXT("READY") : TEXT("LOADING..."));
	Status += FString::Printf(TEXT("\n  Combo BP   : %s"), bComboBPReady ? TEXT("READY") : TEXT("LOADING..."));
	Status += FString::Printf(TEXT("\n  Combo Anim : %s"), bComboAnimReady ? TEXT("READY") : TEXT("LOADING..."));

	GEngine->AddOnScreenDebugMessage(INDEX_NONE, 0.0f, FColor::Cyan, Status, false, FVector2D(1.2f, 1.2f));
}

void UComboComponent::BuildAttackMontageLookup()
{
	AttackMontageLookupMap.Empty(AttackMontageDataAssets.Num());
	for (const FComboMontagePair& Pair : AttackMontageDataAssets)
	{
		if (Pair.KongFuTypeTag.IsValid() && Pair.MontageDataAsset)
		{
			// Emplace 处理：重复 tag 时静默保持第一个（蓝图配置不应有重复）
			AttackMontageLookupMap.Emplace(Pair.KongFuTypeTag, Pair.MontageDataAsset);
		}
	}
	UE_LOG(LogZeroGCombo, Log, TEXT("[BuildAttackMontageLookup] built lookup map with %d entries from %d DataAssets"),
		AttackMontageLookupMap.Num(), AttackMontageDataAssets.Num());
}

void UComboComponent::ResetComboState()
{
	LightAttackCount = 0;
	SpecialAttackCount = 0;
	bIsLightAttackContinuous = true;
	bIsSpecialAttackContinuous = true;
}

void UComboComponent::ResetKongFuAttackCount()
{
	KongFuAttackCount = 0;
	bIsKongFuAttackContinuous = true;
}
