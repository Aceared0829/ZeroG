// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_GetGameplayTags.h"

#include "GameplayTagNotifyHelpers.h"

void UAnimNotifyState_GetGameplayTags::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                    float TotalDuration,
                                                    const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	UAbilitySystemComponent* ASC = ZeroG::TagNotify::ResolveAbilitySystem(MeshComp);
	if (!ASC) return;
	if (GameplayTagsToGet.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("Gameplay tag notify has an empty tag container"));
		return;
	}
	for (const FGameplayTag& Tag : GameplayTagsToGet)
	{
		if (Tag.IsValid())
		{
			ASC->SetLooseGameplayTagCount(Tag, 1, EGameplayTagReplicationState::CountToOwner);
		}
	}
}

void UAnimNotifyState_GetGameplayTags::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                                              const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	UAbilitySystemComponent* ASC = ZeroG::TagNotify::ResolveAbilitySystem(MeshComp);
	if (!ASC) return;
	if (GameplayTagsToGet.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("Gameplay tag notify has an empty tag container"));
		return;
	}
	for (const FGameplayTag& Tag : GameplayTagsToGet)
	{
		if (Tag.IsValid())
		{
			ASC->SetLooseGameplayTagCount(Tag, 0, EGameplayTagReplicationState::CountToOwner);
		}
	}
}
