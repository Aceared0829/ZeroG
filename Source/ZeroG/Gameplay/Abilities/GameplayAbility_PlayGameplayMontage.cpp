// Fill out your copyright notice in the Description page of Project Settings.

#include "GameplayAbility_PlayGameplayMontage.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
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

	// PR3: 缓存当前激活的 SpecHandle + PredictionKey 到 Avatar Character
	// 供后续命中上报 (ReportHitToServer) 关联到本 GA 的预测上下文
	if (AZeroGCharacter* ZeroGChar = Cast<AZeroGCharacter>(ActorInfo->AvatarActor.Get()))
	{
		ZeroGChar->SetCurrentAttackContext(Handle, ActivationInfo.GetActivationPredictionKey());
	}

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

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] CommitAbility FAILED"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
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

	ACharacter* CharacterAvatar = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!CharacterAvatar)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] AvatarActor is not ACharacter"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UAnimInstance* AnimInstance = ActorInfo->GetAnimInstance();
	if (!AnimInstance)
	{
		if (USkeletalMeshComponent* Mesh = CharacterAvatar->GetMesh())
		{
			AnimInstance = Mesh->GetAnimInstance();
		}
	}
	if (!AnimInstance)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] no AnimInstance"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UAnimMontage* ResolvedMontage = MontageData.MontageToPlay.Get();
	if (!IsValid(ResolvedMontage))
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] MontageToPlay not loaded yet — skip this attack. Path=%s"),
			*MontageData.MontageToPlay.ToSoftObjectPath().ToString());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[PlayGameplayMontage::Activate] playing montage=%s rate=%.2f task=%s"),
		*ResolvedMontage->GetName(), MontageData.Rate, *MontageData.TaskInstanceName.ToString());

	UAbilityTask_PlayMontageAndWait* PlayMontageAndWait = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		MontageData.TaskInstanceName,
		ResolvedMontage,
		MontageData.Rate,
		MontageData.StartSection,
		MontageData.bStopWhenAbilityEnds,
		MontageData.AnimRootMotionTranslationScale,
		MontageData.StartTimeSeconds,
		MontageData.bAllowInterruptAfterBlendOut
	);
	if (!PlayMontageAndWait)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[PlayGameplayMontage::Activate] CreatePlayMontageAndWaitProxy FAILED"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	if (GameplayMontage)
	{
		GameplayMontage->AddMotionWarp(CharacterAvatar);
	}

	PlayMontageAndWait->OnInterrupted.AddDynamic(this, &UGameplayAbility_PlayGameplayMontage::OnMontageInterrupted);
	PlayMontageAndWait->OnCancelled.AddDynamic(this, &UGameplayAbility_PlayGameplayMontage::OnMontageCancelled);
	PlayMontageAndWait->OnCompleted.AddDynamic(this, &UGameplayAbility_PlayGameplayMontage::OnMontageComplete);
	PlayMontageAndWait->ReadyForActivation();
	OnMontageStarted();

	UE_LOG(LogZeroGCombo, Log, TEXT("[PlayGameplayMontage::Activate] OK — montage playing"));
}

void UGameplayAbility_PlayGameplayMontage::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                                      const FGameplayAbilityActorInfo* ActorInfo,
                                                      const FGameplayAbilityActivationInfo ActivationInfo,
                                                      bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	if (GameplayMontage && ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		GameplayMontage->RemoveMotionWarp(ActorInfo->AvatarActor.Get());
	}

	// PR3: 清空缓存的攻击上下文（攻击 GA 已结束，后续命中上报不再关联本 GA）
	if (AZeroGCharacter* ZeroGChar = Cast<AZeroGCharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
	{
		ZeroGChar->ClearCurrentAttackContext();
	}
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
	OnMontageCompleteDelegate.Broadcast();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGameplayAbility_PlayGameplayMontage::OnMontageCancelled_Implementation()
{
	OnMontageCancelledDelegate.Broadcast();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGameplayAbility_PlayGameplayMontage::OnMontageInterrupted_Implementation()
{
	OnMontageInterruptedDelegate.Broadcast();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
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
	ASC->ConsumeClientReplicatedTargetData(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey());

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

	// 遍历 TargetData，提取每条 FHitResult 转发 Character 处理
	// FGameplayAbilityTargetData::GetHitResult() 返回 const FHitResult*（nullptr 表示该数据非命中类型）
	for (int32 i = 0; i < TargetData.Data.Num(); ++i)
	{
		if (!TargetData.Data[i].IsValid())
		{
			continue;
		}

		if (const FHitResult* HitResultPtr = TargetData.Data[i]->GetHitResult())
		{
			ZeroGChar->ServerProcessReceivedHit(*HitResultPtr);
		}
	}
}
