// Fill out your copyright notice in the Description page of Project Settings.

#include "GameplayAbility_PlayGameplayMontage.h"
#include "ZeroG/Gameplay/Data/OrdinaryHitTargetData.h"

#include "MontageAbilityPlayback.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "GameplayPrediction.h"

#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Player/ZeroGCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayGameplayMontage, Log, All);

/** ★ 同步加载兜底命中计数器：验证预加载覆盖率，如果频繁命中说明需要增大预加载范围 */
static int32 GSyncLoadFallbackCount = 0;
static constexpr int32 GSyncLoadLogInterval = 10;

UGameplayAbility_PlayGameplayMontage::UGameplayAbility_PlayGameplayMontage()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bRetriggerInstancedAbility = true;
}

void UGameplayAbility_PlayGameplayMontage::PreActivate(const FGameplayAbilitySpecHandle Handle,
                                                       const FGameplayAbilityActorInfo* ActorInfo,
                                                       const FGameplayAbilityActivationInfo ActivationInfo,
                                                       FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
                                                       const FGameplayEventData* TriggerEventData)
{
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
	SelectMontageToPlay();
}

void UGameplayAbility_PlayGameplayMontage::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                           const FGameplayAbilityActorInfo* ActorInfo,
                                                           const FGameplayAbilityActivationInfo ActivationInfo,
                                                           const FGameplayEventData* TriggerEventData)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UGameplayAbility_PlayGameplayMontage::ActivateAbility);

	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UE_LOG(LogZeroGCombo, Log, TEXT("[PlayGameplayMontage::Activate] START GA=%s"), *GetName());

	// PR3: 服务器端注册 TargetData 接收委托
	// 引擎 API: AbilityTargetDataSetDelegate(SpecHandle, PredKey) 按 (Handle, Key) 索引（非 tag-keyed）
	// 参考: AbilityTask_WaitTargetData.cpp:565
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			const FPredictionKey ActKey = ActivationInfo.GetActivationPredictionKey();
			ASC->AbilityTargetDataSetDelegate(Handle, ActKey)
			    .AddUObject(this, &UGameplayAbility_PlayGameplayMontage::OnTargetDataReplicated);
			// 防止数据先于委托到达：立即检查并触发已缓存的数据
			ASC->CallReplicatedTargetDataDelegatesIfSet(Handle, ActKey);
		}
	}

	if (!GameplayMontage)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] GameplayMontage is NULL — did SelectMontageToPlay assign it?"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[PlayGameplayMontage::Activate] GameplayMontage=%s"), *GameplayMontage->GetName());

	FMontagePlayDataOfSoftRef& MontageData = GameplayMontage->MontagePlayData;

	// ★ 定向同步兜底：如果动画未驻留内存，只同步加载要播放的那一个 ★
	// 不依赖全部预载完成，每次攻击保底只加载自身需要的动画文件。
	if (!MontageData.MontageToPlay.IsNull() && !MontageData.MontageToPlay.IsValid())
	{
		++GSyncLoadFallbackCount;
		UE_LOG(LogPlayGameplayMontage, Warning, TEXT("[SyncLoadFallback] count=%d path=%s — preload may not have completed in time"),
			GSyncLoadFallbackCount, *MontageData.MontageToPlay.ToSoftObjectPath().ToString());
		MontageData.MontageToPlay.LoadSynchronous();
	}

	if (!FZeroGMontagePlayback::Start(*this, MontagePlayDataSoftRefToHardRef(MontageData),
		[this](ACharacter* Avatar)
		{
			if (IsValid(GameplayMontage))
			{
				GameplayMontage->AddMotionWarp(Avatar);
			}
		}))
	{
		return;
	}
	// ReadyForActivation can synchronously interrupt the preceding ability. Publish
	// this activation only after playback succeeds and that cleanup has finished.
	if (AZeroGCharacter* Character = Cast<AZeroGCharacter>(ActorInfo->AvatarActor.Get()))
	{
		Character->SetCurrentAttackContext(Handle, ActivationInfo.GetActivationPredictionKey());
	}
	OnMontageStarted();

	UE_LOG(LogZeroGCombo, Log, TEXT("[PlayGameplayMontage::Activate] OK — montage playing"));
}

void UGameplayAbility_PlayGameplayMontage::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                                      const FGameplayAbilityActorInfo* ActorInfo,
                                                      const FGameplayAbilityActivationInfo ActivationInfo,
                                                      bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get())
		{
			ASC->AbilityTargetDataSetDelegate(Handle, ActivationInfo.GetActivationPredictionKey()).RemoveAll(this);
		}
	}
	// Super can broadcast end delegates that immediately activate the next attack.
	AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (AZeroGCharacter* Character = Cast<AZeroGCharacter>(Avatar))
	{
		Character->ClearCurrentAttackContext(Handle, ActivationInfo.GetActivationPredictionKey());
	}
	if (FZeroGMontagePlayback::Detach(*this) && GameplayMontage && Avatar)
	{
		GameplayMontage->RemoveMotionWarp(Avatar);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGameplayAbility_PlayGameplayMontage::SelectMontageToPlay_Implementation()
{
	
}

void UGameplayAbility_PlayGameplayMontage::OnMontageStarted_Implementation()
{
	OnMontageStartedDelegate.Broadcast();
}

void UGameplayAbility_PlayGameplayMontage::OnMontageComplete_Implementation()
{
	FZeroGMontagePlayback::Finish(*this, OnMontageCompleteDelegate, false);
}

void UGameplayAbility_PlayGameplayMontage::OnMontageCancelled_Implementation()
{
	FZeroGMontagePlayback::Finish(*this, OnMontageCancelledDelegate, true);
}

void UGameplayAbility_PlayGameplayMontage::OnMontageInterrupted_Implementation()
{
	FZeroGMontagePlayback::Finish(*this, OnMontageInterruptedDelegate, false);
}

void UGameplayAbility_PlayGameplayMontage::OnTargetDataReplicated(
    const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ApplicationTag)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UGameplayAbility_PlayGameplayMontage::OnTargetDataReplicated);

	UAbilitySystemComponent* ASC = GetCurrentActorInfo() ? GetCurrentActorInfo()->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PR3] OnTargetDataReplicated: ASC is null"));
		return;
	}

	// 消费数据（避免重复触发）— 参考 AbilityTask_WaitTargetData.cpp:582
	const FGameplayAbilityTargetDataHandle Received = TargetData;
	const FGameplayAbilitySpecHandle AttackHandle = CurrentSpecHandle;
	const FPredictionKey AttackKey = CurrentActivationInfo.GetActivationPredictionKey();
	ASC->ConsumeClientReplicatedTargetData(AttackHandle, AttackKey);

	// 仅处理命中 channel tag（过滤其他用途的 TargetData）
	if (ApplicationTag != FComboGameplayTag::TAG_TargetData_Hit)
	{
		return;
	}

	AZeroGCharacter* ZeroGChar = Cast<AZeroGCharacter>(GetCurrentActorInfo()->AvatarActor.Get());
	if (!ZeroGChar)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PR3] OnTargetDataReplicated: AvatarActor is not AZeroGCharacter"));
		return;
	}

	for (const auto& Entry : Received.Data)
	{
		if (!Entry || Entry->GetScriptStruct() != FGameplayAbilityTargetData_OrdinaryHit::StaticStruct()) continue;
		const auto& Report = static_cast<const FGameplayAbilityTargetData_OrdinaryHit&>(*Entry);
		if (Report.ActivationKey == AttackKey.Current)
		{
			ZeroGChar->ServerProcessReceivedHit(Report.HitResult, AttackHandle, AttackKey, Report.Segment);
		}
	}
}
