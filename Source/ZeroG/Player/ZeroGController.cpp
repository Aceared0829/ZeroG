// Fill out your copyright notice in the Description page of Project Settings.


#include "ZeroGController.h"

#include "AbilitySystemComponent.h"
#include "ZeroGPlayerState.h"

void AZeroGController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	if (PS)
	{
		UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		if (ASC)
		{
			ASC->RefreshAbilityActorInfo();
		}
	}
}

UAbilitySystemComponent* AZeroGController::GetAbilitySystemComponent() const
{
	AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	return PS?PS->GetAbilitySystemComponent():nullptr;
}
