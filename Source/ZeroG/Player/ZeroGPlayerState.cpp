// Fill out your copyright notice in the Description page of Project Settings.


#include "ZeroGPlayerState.h"

#include "AbilitySystemComponent.h"

#include "Net/UnrealNetwork.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"

AZeroGPlayerState::AZeroGPlayerState()
{
	SetNetUpdateFrequency(100.0f);
	bReplicates = true;
	
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	check(AbilitySystemComponent);
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet_PlayerState = CreateDefaultSubobject<UAttributeSet_PlayerState>(TEXT("AttributeSet_ZeroGPlayer"));
	check(AttributeSet_PlayerState);
	
	AttributeSet_AttackProperty = CreateDefaultSubobject<UAttributeSet_AttackProperty>(TEXT("AttributeSet_AttackProperty"));
	check(AttributeSet_PlayerState);
}

void AZeroGPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AZeroGPlayerState,AbilitySystemComponent);
}

UAbilitySystemComponent* AZeroGPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
