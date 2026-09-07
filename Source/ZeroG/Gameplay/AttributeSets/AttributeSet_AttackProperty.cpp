// Fill out your copyright notice in the Description page of Project Settings.


#include "AttributeSet_AttackProperty.h"

#include "Net/UnrealNetwork.h"

UAttributeSet_AttackProperty::UAttributeSet_AttackProperty()
{
	InitAttackBaseValue(1.0f);
}

void UAttributeSet_AttackProperty::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UAttributeSet_AttackProperty,AttackBaseValue,COND_None,REPNOTIFY_OnChanged);
}

void UAttributeSet_AttackProperty::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetAttackBaseValueAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UAttributeSet_AttackProperty::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue,
	float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
}
