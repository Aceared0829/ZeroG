// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_GetAGameplayTag.h"

#include "GameplayTagNotifyHelpers.h"

void UAnimNotifyState_GetAGameplayTag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                   float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	UAbilitySystemComponent* ASC = ZeroG::TagNotify::ResolveAbilitySystem(MeshComp);
	if (!ASC) return;
	if (!GameplayTagToGet.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Gameplay tag notify has no valid tag"));
		return;
	}
	ASC->SetLooseGameplayTagCount(GameplayTagToGet, 1, EGameplayTagReplicationState::CountToOwner);
}

void UAnimNotifyState_GetAGameplayTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	UAbilitySystemComponent* ASC = ZeroG::TagNotify::ResolveAbilitySystem(MeshComp);
	if (!ASC) return;
	if (!GameplayTagToGet.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Gameplay tag notify has no valid tag"));
		return;
	}
	ASC->SetLooseGameplayTagCount(GameplayTagToGet, 0, EGameplayTagReplicationState::CountToOwner);
}
