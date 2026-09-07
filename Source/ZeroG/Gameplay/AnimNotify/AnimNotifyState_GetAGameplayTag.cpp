// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_GetAGameplayTag.h"

#include "AbilitySystemComponent.h"

#include "Components/SkeletalMeshComponent.h"

#include "ZeroG/Player/ZeroGCharacter.h"

void UAnimNotifyState_GetAGameplayTag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                   float TotalDuration, const FAnimNotifyEventReference& EventReference)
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
	if (GameplayTagToGet.IsValid())
	{
		AbilitySystemComponent->SetLooseGameplayTagCount(GameplayTagToGet,1,EGameplayTagReplicationState::CountToOwner);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UAnimNotifyState_GetAGameplayTag::NotifyBegin GameplayTagToGet is not valid"));
	}
}

void UAnimNotifyState_GetAGameplayTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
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
	if (GameplayTagToGet.IsValid())
	{
		AbilitySystemComponent->SetLooseGameplayTagCount(GameplayTagToGet,0,EGameplayTagReplicationState::CountToOwner);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UAnimNotifyState_GetAGameplayTag::NotifyBegin GameplayTagToGet is not valid"));
	}
}
