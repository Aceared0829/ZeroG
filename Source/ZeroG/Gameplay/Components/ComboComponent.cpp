// Fill out your copyright notice in the Description page of Project Settings.


#include "ComboComponent.h"

#include "Engine/AssetManager.h"
#include "Engine/Engine.h"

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

	SetComponentTickEnabled(bShowPreloadDebugHUD);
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

UGameplayMontage* UComboComponent::FindSwitchAttack(const FGameplayTag& TargetTag) const
{
	const UDataAsset_ComboOfMontage* Asset = AttackMontageLookupMap.FindRef(TargetTag);
	return Asset ? Asset->SwitchWeaponAttackMontage.Get() : nullptr;
}

void UComboComponent::UpdateAttackMontage(const FGameplayTag& NewKongFuGameplayTag)
{
	ActiveComboAsset = NewKongFuGameplayTag.IsValid() ? AttackMontageLookupMap.FindRef(NewKongFuGameplayTag).Get() : nullptr;
	if (UDataAsset_ComboOfMontage* Asset = ActiveComboAsset.Get())
	{
		ResolveComboCacheFromAsset(Asset);
		return;
	}

	// 未配置空手武学时清掉上一把武器的动作，避免继续使用旧连招。
	LightAttackMontagesCurrentToPlay.Reset();
	SpecialAttackMontagesCurrentToPlay.Reset();
	KongFuAttackMontagesCurrentToPlay.Reset();
	HeavyAttackStartMontageCurrentToPlay = nullptr;
	HeavyAttackChargeMontageCurrentToPlay = nullptr;
	HeavyAttackReleaseMontageCurrentToPlay = nullptr;
	SpecialKongFuAttackMontageCurrentToPlay = nullptr;
	SwitchWeaponAttackMontageCurrentToPlay = nullptr;
	if (NewKongFuGameplayTag.IsValid())
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("No combo data for %s"), *NewKongFuGameplayTag.ToString());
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

    DodgeDataHandle = StreamableManager.RequestAsyncLoad(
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
    MontageDataAssetPaths.Add(DodgeMontageDataAsset.ToSoftObjectPath());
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

    CachedDodgeStreamableHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
        MoveTemp(MontageDataAssetPaths), FStreamableDelegate::CreateUObject(this, &UComboComponent::OnMontageLoaded));
    DodgeDataHandle.Reset();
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
	TSet<UDataAsset_ComboOfMontage*> Assets;
	for (const FComboMontagePair& Pair : AttackMontageDataAssets)
	{
		if (Pair.MontageDataAsset)
		{
			Assets.Add(Pair.MontageDataAsset);
		}
	}

	// LoadAllClassesAsync 也可能同步回调，先确定去重后的总数。
	struct FPendingAnimations
	{
		int32 Remaining = 0;
		TSet<FSoftObjectPath> Paths;
	};
	auto Pending = MakeShared<FPendingAnimations>();
	Pending->Remaining = Assets.Num();
	for (UDataAsset_ComboOfMontage* Source : Assets)
	{
		Source->LoadAllClassesAsync([WeakThis = MakeWeakObjectPtr(this), WeakAsset = MakeWeakObjectPtr(Source), Pending]()
		{
			UComboComponent* Component = WeakThis.Get();
			if (!Component) return;

			if (UDataAsset_ComboOfMontage* Asset = WeakAsset.Get())
			{
				// 在加载完成之前已经拔剑时，只刷新当前仍选中的武学。
				if (Component->ActiveComboAsset.Get() == Asset)
				{
					Component->ResolveComboCacheFromAsset(Asset);
				}

				TArray<UGameplayMontage*> Montages;
				for (uint8 Index = 0; Index < static_cast<uint8>(EComboAttackType::Count); ++Index)
				{
					Asset->GetMontagesByTypeInto(static_cast<EComboAttackType>(Index), Montages);
					for (const UGameplayMontage* Montage : Montages)
					{
						if (Montage && !Montage->MontagePlayData.MontageToPlay.IsNull())
						{
							Pending->Paths.Add(Montage->MontagePlayData.MontageToPlay.ToSoftObjectPath());
						}
					}
				}
			}

			// 已在内存中的动画也要持有，避免换武器时覆盖上一次的加载句柄。
			if (--Pending->Remaining == 0 && !Pending->Paths.IsEmpty())
			{
				Component->CachedComboStreamableHandle =
					UAssetManager::GetStreamableManager().RequestAsyncLoad(Pending->Paths.Array());
			}
		});
	}
}

void UComboComponent::ResolveComboCacheFromAsset(UDataAsset_ComboOfMontage* Asset)
{
	if (!Asset) return;

	UE_LOG(LogZeroGCombo, Verbose, TEXT("[ResolveCache] populating from DataAsset=%s"), *Asset->GetName());

	TArray<UGameplayMontage*> Temp;
	auto ResolveArray = [Asset, &Temp](EComboAttackType Type, TArray<TObjectPtr<UGameplayMontage>>& Out)
	{
		Out.Reset();
		Asset->GetMontagesByTypeInto(Type, Temp);
		Out.Reserve(Temp.Num());
		for (UGameplayMontage* M : Temp)
		{
			Out.Add(M);
		}
		UE_LOG(LogZeroGCombo, Verbose, TEXT("[ResolveCache]   %s = %d montages"), *UEnum::GetValueAsString(Type), Out.Num());
	};

	auto ResolveSingle = [Asset, &Temp](EComboAttackType Type, TObjectPtr<UGameplayMontage>& Out)
	{
		Asset->GetMontagesByTypeInto(Type, Temp);
		Out = (Temp.Num() > 0) ? Temp[0] : nullptr;
		UE_LOG(LogZeroGCombo, Verbose, TEXT("[ResolveCache]   %s = %s"), *UEnum::GetValueAsString(Type), Out ? *Out->GetName() : TEXT("NULL"));
	};

	ResolveArray(EComboAttackType::LightAttack,         LightAttackMontagesCurrentToPlay);
	ResolveArray(EComboAttackType::SpecialAttack,       SpecialAttackMontagesCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttack,        HeavyAttackStartMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttackCharge,  HeavyAttackChargeMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::HeavyAttackRelease, HeavyAttackReleaseMontageCurrentToPlay);
	ResolveArray(EComboAttackType::KongFuAttack,        KongFuAttackMontagesCurrentToPlay);
	ResolveSingle(EComboAttackType::SpecialKongFuAttack, SpecialKongFuAttackMontageCurrentToPlay);
	ResolveSingle(EComboAttackType::SwitchWeaponAttack, SwitchWeaponAttackMontageCurrentToPlay);

	UE_LOG(LogZeroGCombo, Verbose, TEXT("[ResolveCache] DONE"));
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
