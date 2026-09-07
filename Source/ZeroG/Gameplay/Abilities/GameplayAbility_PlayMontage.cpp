// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_PlayMontage.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"

#include "Animation/AnimMontage.h"

#include "Components/SkeletalMeshComponent.h"

#include "GameFramework/Character.h"

UGameplayAbility_PlayMontage::UGameplayAbility_PlayMontage()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bRetriggerInstancedAbility = true;
}

void UGameplayAbility_PlayMontage::PreActivate(const FGameplayAbilitySpecHandle Handle,
                                               const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                               FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate, const FGameplayEventData* TriggerEventData)
{
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
	SelectMontageToPlay();
}

void UGameplayAbility_PlayMontage::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                   const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
                                                   const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_PlayMontage::ActivateAbility CommitAbility Failed"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}
	
	// 1. 获取 Avatar (Character)
	ACharacter* CharacterAvatar = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	if (!CharacterAvatar)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_PlayMontage::ActivateAbility AvatarActor is not ACharacter (Avatar=%s)"), *GetNameSafe(ActorInfo->AvatarActor.Get()));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// 2. 尝试从 ActorInfo 获取 AnimInstance
	UAnimInstance* AnimInstance = ActorInfo->GetAnimInstance();

	// 3. 如果 ActorInfo 里没有，手动从 Character 的 Mesh 获取作为备选方案
	if (!AnimInstance)
	{
		if (USkeletalMeshComponent* Mesh = CharacterAvatar->GetMesh())
		{
			AnimInstance = Mesh->GetAnimInstance();
		}
	}

	// 4. 最终检查 AnimInstance 是否有效
	if (!AnimInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_PlayMontage::ActivateAbility Failed to find AnimInstance on Character: %s"), *CharacterAvatar->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}
	

	//检测当前蒙太奇是否可以播放
	if (!IsValid(MontagePlayData.MontageToPlay))
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_PlayMontage::ActivateAbility MontageToPlay is Invalid"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}
	
	UAbilityTask_PlayMontageAndWait* PlayMontageAndWait = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		MontagePlayData.TaskInstanceName,
		MontagePlayData.MontageToPlay,
		MontagePlayData.Rate,
		MontagePlayData.StartSection,
		MontagePlayData.bStopWhenAbilityEnds,
		MontagePlayData.AnimRootMotionTranslationScale,
		MontagePlayData.StartTimeSeconds,
		MontagePlayData.bAllowInterruptAfterBlendOut
	);
	if (!PlayMontageAndWait)
	{
		UE_LOG(LogTemp,Warning,TEXT("UGameplayAbility_PlayMontage::ActivateAbility CreatePlayMontageAndWaitProxy Failed"));
		EndAbility(Handle,ActorInfo,ActivationInfo,true,false);
		return;
	}
	
	AddMotionWarp();
	
	//绑定回调函数
	PlayMontageAndWait->OnInterrupted.AddDynamic(this,&UGameplayAbility_PlayMontage::OnMontageInterrupted);
	PlayMontageAndWait->OnCancelled.AddDynamic(this,&UGameplayAbility_PlayMontage::OnMontageCancelled);
	PlayMontageAndWait->OnCompleted.AddDynamic(this,&UGameplayAbility_PlayMontage::OnMontageComplete);
	PlayMontageAndWait->ReadyForActivation();
	OnMontageStarted();
}

void UGameplayAbility_PlayMontage::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	RemoveMotionWarp();
}

void UGameplayAbility_PlayMontage::SelectMontageToPlay_Implementation()
{
	
}

void UGameplayAbility_PlayMontage::OnMontageStarted_Implementation()
{
	OnMontageStartedDelegate.Broadcast();
}

void UGameplayAbility_PlayMontage::OnMontageComplete_Implementation()
{
	OnMontageCompleteDelegate.Broadcast();
	EndAbility(CurrentSpecHandle,CurrentActorInfo,CurrentActivationInfo,true,false);
}

void UGameplayAbility_PlayMontage::OnMontageCancelled_Implementation()
{
	OnMontageCancelledDelegate.Broadcast();
	EndAbility(CurrentSpecHandle,CurrentActorInfo,CurrentActivationInfo,true,true);
}

void UGameplayAbility_PlayMontage::OnMontageInterrupted_Implementation()
{
	OnMontageInterruptedDelegate.Broadcast();
	EndAbility(CurrentSpecHandle,CurrentActorInfo,CurrentActivationInfo,true,false);
}

void UGameplayAbility_PlayMontage::AddMotionWarp_Implementation()
{
}

void UGameplayAbility_PlayMontage::RemoveMotionWarp_Implementation()
{
}
