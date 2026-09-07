// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ZeroG/Gameplay/GameplayEffects/Components/GameplayEffectComponent_NotifyDurationGERemoved.h"
#include "GameplayEffectComponent_DurationTry.generated.h"

/**
 *
 */
UCLASS()
class ZEROG_API UGameplayEffectComponent_DurationTry : public UGameplayEffectComponent_NotifyDurationGERemoved
{
	GENERATED_BODY()
	
protected:
	virtual void OnDurationGENaturalRemoved(FActiveGameplayEffectHandle CurrentHandle) const override;
	virtual void OnDurationGEPrematureRemoved(FActiveGameplayEffectHandle CurrentHandle) const override;
};
