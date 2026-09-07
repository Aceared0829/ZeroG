// Fill out your copyright notice in the Description page of Project Settings.


#include "DataAsset_AttributeSet_PlayerState.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"

void UDataAsset_AttributeSet_PlayerState::SetDefaultValueToAttributeSet(UAttributeSet_PlayerState* AttributeSet)
{
	if (!AttributeSet)
	{
		UE_LOG(LogTemp, Warning, TEXT("UDataAsset_AttributeSet_PlayerState::SetDefaultValueToAttributeSet AttributeSet is null"));
		return;
	}
	AttributeSet->SetMaxHealth(MaxHealth);
	AttributeSet->SetCurrentHealth(AttributeSet->GetMaxHealth());
	AttributeSet->SetAttack(Attack);
	AttributeSet->SetDefense(Defense);
	AttributeSet->SetDamageReductionPercent(DamageReductionPercent);
}
