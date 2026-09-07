// Fill out your copyright notice in the Description page of Project Settings.


#include "BossAttackComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

#include "ZeroG/Boss/LogZeroGBoss.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Helpers/KismetGameplayAbilitySystemLibrary.h"

DEFINE_LOG_CATEGORY(LogZeroGBoss);


// Sets default values for this component's properties
UBossAttackComponent::UBossAttackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}


// Called when the game starts
void UBossAttackComponent::BeginPlay()
{
	Super::BeginPlay();

	BeginPlayTimestamp_Boss = FPlatformTime::Seconds();
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp] BeginPlay — owner=%s"), *GetNameSafe(GetOwner()));
	PreLoadBossComboAsset();
}


// Called every frame
void UBossAttackComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                          FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

bool UBossAttackComponent::Attack()
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Attack] START — owner=%s"), *GetNameSafe(GetOwner()));

	if (!BossAttackAbilityClass)
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::Attack] BossAttackAbilityClass NOT SET"));
		NotifyAttackFinished(false);
		return false;
	}

	// ★ 资产就绪检查 + 4s 超时保护 ★
	// 正常情况：异步预加载完成 → bBossAssetsReady=true → 直接攻击
	// 未就绪 < 4s：返回 false，BTTask 自动重试（零卡顿）
	// 未就绪 >= 4s：走同步加载兜底（极端情况保证 Boss 能攻击）
	if (!bBossAssetsReady)
	{
		const double Elapsed = FPlatformTime::Seconds() - BeginPlayTimestamp_Boss;
		if (Elapsed < BossAssetLoadTimeoutSeconds)
		{
			UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Attack] assets not ready (%.1fs/%.1fs), retry later"), Elapsed, BossAssetLoadTimeoutSeconds);
			NotifyAttackFinished(false);
			return false;
		}

		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::Attack] TIMEOUT (%.1fs >= %.1fs) — falling back to sync load!"), Elapsed, BossAssetLoadTimeoutSeconds);

		// 超时同步兜底
		UDataAsset_BossComboOfMontage* DataAsset = BossAttackDataAsset.Get();
		if (!DataAsset && !BossAttackDataAsset.IsNull())
		{
			DataAsset = BossAttackDataAsset.LoadSynchronous();
		}
		if (DataAsset && !DataAsset->IsAllMontagesReady())
		{
			DataAsset->LoadAllClassesSync();
		}
		bBossAssetsReady = (DataAsset && DataAsset->BossAttackMontages.Num() > 0);
		UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Attack] sync fallback complete — bBossAssetsReady=%d"), bBossAssetsReady);
	}

	if (!AbilitySystemComponent.IsValid())
	{
		AActor* OwnerActor = GetOwner();
		if (!IsValid(OwnerActor) || !OwnerActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
		{
			UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::Attack] Owner missing IAbilitySystemInterface"));
			NotifyAttackFinished(false);
			return false;
		}

		if (IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(OwnerActor))
		{
			AbilitySystemComponent = AbilitySystemInterface->GetAbilitySystemComponent();
		}
	}

	if (!AbilitySystemComponent.IsValid())
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::Attack] ASC still invalid after attempt"));
		NotifyAttackFinished(false);
		return false;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Attack] activating GA class=%s"), *GetNameSafe(BossAttackAbilityClass));

	const bool bActivated = AbilitySystemComponent->TryActivateAbilityByClass(BossAttackAbilityClass);
	if (!bActivated)
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::Attack] TryActivateAbilityByClass FAILED — is ability granted? tags blocking?"));
		NotifyAttackFinished(false);
	}
	else
	{
		UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Attack] OK — GA activated"));
	}

	return bActivated;
}

void UBossAttackComponent::NotifyAttackFinished(bool bSucceeded)
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::Notify] bSucceeded=%d"), bSucceeded);
	AttackFinishedDelegate.Broadcast(bSucceeded);
}

UGameplayMontage* UBossAttackComponent::GetRandomBossAttackMontage() const
{
	// ★ 资产未就绪 → 返回 nullptr。Attack() 的 4s 超时保护会处理同步兜底。★
	if (!bBossAssetsReady)
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::GetRandom] called before assets ready"));
		return nullptr;
	}

	// DataAsset 应该已经加载（Attack() 的同步兜底已确保）
	UDataAsset_BossComboOfMontage* DataAsset = BossAttackDataAsset.Get();
	if (DataAsset == nullptr)
	{
		UE_LOG(LogZeroGBoss, Error, TEXT("[BossAttackComp::GetRandom] BossAttackDataAsset is NULL"));
		return nullptr;
	}

	// BP 类应该已经加载并实例化
	if (!DataAsset->IsAllMontagesReady())
	{
		UE_LOG(LogZeroGBoss, Error, TEXT("[BossAttackComp::GetRandom] BP classes not ready despite bBossAssetsReady=true"));
		return nullptr;
	}

	// 随机选取一个 montage
	UGameplayMontage* SelectedMontage = DataAsset->GetRandomBossAttackMontage();
	if (!SelectedMontage)
	{
		UE_LOG(LogZeroGBoss, Error, TEXT("[BossAttackComp::GetRandom] GetRandomBossAttackMontage returned NULL"));
		return nullptr;
	}

	// ★ 定向同步加载 ★ 只加载要播的那一个动画（已经是最后防线，异步预载完成时极少触发）
	FMontagePlayDataOfSoftRef& PlayData = SelectedMontage->MontagePlayData;
	if (!PlayData.MontageToPlay.IsNull() && !PlayData.MontageToPlay.IsValid())
	{
		UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::GetRandom] targeted sync load: montage=%s → anim=%s"),
			*SelectedMontage->GetName(),
			*PlayData.MontageToPlay.ToSoftObjectPath().ToString());
		PlayData.MontageToPlay.LoadSynchronous();
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::GetRandom] DataAsset=%s → Montage=%s"),
		*DataAsset->GetName(), *SelectedMontage->GetName());

	return SelectedMontage;
}

void UBossAttackComponent::PreLoadBossComboAsset() const
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::PreLoad] BEGIN"));

	UDataAsset_BossComboOfMontage* DataAsset = BossAttackDataAsset.Get();
	if (DataAsset == nullptr && !BossAttackDataAsset.IsNull())
	{
		UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::PreLoad] DataAsset not loaded — sync fallback"));
		DataAsset = BossAttackDataAsset.LoadSynchronous();
	}

	if (!DataAsset)
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::PreLoad] BossAttackDataAsset is NULL — SKIP"));
		return;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::PreLoad] async loading BP classes from DataAsset=%s"), *DataAsset->GetName());

	// Step 1: 异步加载 UGameplayMontage 的 BP 子类 → NewObject 实例化
	DataAsset->LoadAllClassesAsync([this, DataAsset]()
	{
		const double Elapsed = (FPlatformTime::Seconds() - BeginPlayTimestamp_Boss) * 1000.0;
		UE_LOG(LogZeroGBoss, Log, TEXT("[Timeline] T=%.0fms  Boss BP classes READY DataAsset=%s"), Elapsed, *DataAsset->GetName());

		// Step 2: 预加载底层 UAnimMontage 资产（修复卡顿的关键）
		PreLoadBossAnimationAssets();
	});
}

void UBossAttackComponent::PreLoadBossAnimationAssets() const
{
	UDataAsset_BossComboOfMontage* DataAsset = BossAttackDataAsset.Get();
	if (!DataAsset)
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossAttackComp::PreLoadAnims] DataAsset null"));
		return;
	}

	// 收集所有 UGameplayMontage 实例内部的 TSoftObjectPtr<UAnimMontage>
	TSet<FSoftObjectPath> AnimPaths;
	for (const TObjectPtr<UGameplayMontage>& Montage : DataAsset->BossAttackMontages)
	{
		if (!Montage)
		{
			continue;
		}
		const FMontagePlayDataOfSoftRef& Data = Montage->MontagePlayData;
		if (!Data.MontageToPlay.IsNull() && !Data.MontageToPlay.IsValid())
		{
			AnimPaths.Add(Data.MontageToPlay.ToSoftObjectPath());
		}
	}

	if (AnimPaths.IsEmpty())
	{
		UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::PreLoadAnims] all animations already loaded — mark ready"));
		bBossAssetsReady = true;
		bBossAnimationsPreloaded = true;
		return;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossAttackComp::PreLoadAnims] async loading %d animation(s)..."), AnimPaths.Num());

	TArray<FSoftObjectPath> PathArray;
	PathArray.Reserve(AnimPaths.Num());
	for (const FSoftObjectPath& Path : AnimPaths)
	{
		PathArray.Add(Path);
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	CachedBossStreamableHandle = Streamable.RequestAsyncLoad(PathArray, [this, Count = PathArray.Num()]()
	{
		const double Elapsed = (FPlatformTime::Seconds() - BeginPlayTimestamp_Boss) * 1000.0;
		bBossAssetsReady = true;
		bBossAnimationsPreloaded = true;
		UE_LOG(LogZeroGBoss, Log, TEXT("[Timeline] T=%.0fms  Boss Animation READY (%d animations)"), Elapsed, Count);
	});
}
