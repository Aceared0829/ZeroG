// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayEffectComponent_DurationTry.h"

void UGameplayEffectComponent_DurationTry::OnDurationGENaturalRemoved(FActiveGameplayEffectHandle CurrentHandle) const
{
	Super::OnDurationGENaturalRemoved(CurrentHandle);
	UE_LOG(LogTemp,Log,TEXT("Duration Try Natural Removed"));
}

void UGameplayEffectComponent_DurationTry::OnDurationGEPrematureRemoved(FActiveGameplayEffectHandle CurrentHandle) const
{
	Super::OnDurationGEPrematureRemoved(CurrentHandle);
	UE_LOG(LogTemp,Log,TEXT("Duration Try Premature Removed"));
}
