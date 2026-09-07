// Fill out your copyright notice in the Description page of Project Settings.


#include "AttributeSet_PlayerState.h"

#include "Net/UnrealNetwork.h"

UAttributeSet_PlayerState::UAttributeSet_PlayerState()
{
	MaxHealth = 100.0f;
	CurrentHealth = 100.0f;
	Attack = 10.0f;
	Defense = 5.0f;
	DamageReductionPercent = 2.0f;
}

void UAttributeSet_PlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_PlayerState, MaxHealth, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_PlayerState, CurrentHealth, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_PlayerState, Attack, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_PlayerState, Defense, COND_None, REPNOTIFY_OnChanged);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_PlayerState, DamageReductionPercent, COND_None, REPNOTIFY_OnChanged);
}

void UAttributeSet_PlayerState::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.1f);
	}
	if (Attribute == GetCurrentHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	if (Attribute == GetAttackAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	if (Attribute == GetDefenseAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	if (Attribute == GetDamageReductionPercentAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UAttributeSet_PlayerState::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	
	if (Attribute == GetCurrentHealthAttribute()||Attribute == GetMaxHealthAttribute())
	{
		OnHealthChanged.Broadcast(GetCurrentHealth(), GetMaxHealth());
	}
}

void UAttributeSet_PlayerState::OnRep_MaxHealth()
{
}

void UAttributeSet_PlayerState::OnRep_CurrentHealth()
{
}
