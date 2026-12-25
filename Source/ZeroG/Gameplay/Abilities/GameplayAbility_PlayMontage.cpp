// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_PlayMontage.h"

#include "MontageAbilityPlayback.h"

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

	if (!FZeroGMontagePlayback::Start(*this, MontagePlayData,
		[this](ACharacter*) { AddMotionWarp(); }))
	{
		return;
	}
	OnMontageStarted();
}

void UGameplayAbility_PlayMontage::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (FZeroGMontagePlayback::Detach(*this))
	{
		RemoveMotionWarp();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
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
	FZeroGMontagePlayback::Finish(*this, OnMontageCompleteDelegate, false);
}

void UGameplayAbility_PlayMontage::OnMontageCancelled_Implementation()
{
	FZeroGMontagePlayback::Finish(*this, OnMontageCancelledDelegate, true);
}

void UGameplayAbility_PlayMontage::OnMontageInterrupted_Implementation()
{
	FZeroGMontagePlayback::Finish(*this, OnMontageInterruptedDelegate, false);
}

void UGameplayAbility_PlayMontage::AddMotionWarp_Implementation()
{
}

void UGameplayAbility_PlayMontage::RemoveMotionWarp_Implementation()
{
}
