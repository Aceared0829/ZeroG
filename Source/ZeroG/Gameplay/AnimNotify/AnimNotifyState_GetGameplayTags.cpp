// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_GetGameplayTags.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotifyState_GetGameplayTags::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                    float TotalDuration,
                                                    const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		UE_LOG(LogTemp, Error, TEXT("OwnerActor is NULL"));
		return;
	}

	IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(OwnerActor);
	if (!AbilitySystemInterface)
	{
		UE_LOG(LogTemp, Error, TEXT("AbilitySystemInterface is NULL"));
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = AbilitySystemInterface->GetAbilitySystemComponent();
	if (!AbilitySystemComponent)
	{
		UE_LOG(LogTemp, Error, TEXT("AbilitySystemComponent is NULL"));
		return;
	}

	if (GameplayTagsToGet.Num() <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("UAnimNotifyState_GetGameplayTags::NotifyBegin GameplayTagsToGet is empty"));
		return;
	}

	TArray<FGameplayTag> GameplayTags;
	GameplayTagsToGet.GetGameplayTagArray(GameplayTags);
	for (const FGameplayTag& GameplayTag : GameplayTags)
	{
		if (GameplayTag.IsValid())
		{
			AbilitySystemComponent->SetLooseGameplayTagCount(GameplayTag, 1, EGameplayTagReplicationState::CountToOwner);
		}
	}
}

void UAnimNotifyState_GetGameplayTags::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                                              const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		UE_LOG(LogTemp, Error, TEXT("OwnerActor is NULL"));
		return;
	}

	IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(OwnerActor);
	if (!AbilitySystemInterface)
	{
		UE_LOG(LogTemp, Error, TEXT("AbilitySystemInterface is NULL"));
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = AbilitySystemInterface->GetAbilitySystemComponent();
	if (!AbilitySystemComponent)
	{
		UE_LOG(LogTemp, Error, TEXT("AbilitySystemComponent is NULL"));
		return;
	}

	if (GameplayTagsToGet.Num() <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("UAnimNotifyState_GetGameplayTags::NotifyEnd GameplayTagsToGet is empty"));
		return;
	}

	TArray<FGameplayTag> GameplayTags;
	GameplayTagsToGet.GetGameplayTagArray(GameplayTags);
	for (const FGameplayTag& GameplayTag : GameplayTags)
	{
		if (GameplayTag.IsValid())
		{
			AbilitySystemComponent->SetLooseGameplayTagCount(GameplayTag, 0, EGameplayTagReplicationState::CountToOwner);
		}
	}
}
