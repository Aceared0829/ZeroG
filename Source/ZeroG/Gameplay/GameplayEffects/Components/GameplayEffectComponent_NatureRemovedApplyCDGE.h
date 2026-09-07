// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectComponent_NotifyDurationGERemoved.h"
#include "GameplayEffectComponent_NatureRemovedApplyCDGE.generated.h"

/**
 * 
 */
UCLASS()
// ReSharper disable once CppUE4CodingStandardNamingViolationWarning
class ZEROG_API UGameplayEffectComponent_RemovedApplyCDGE : public UGameplayEffectComponent_NotifyDurationGERemoved
{
	GENERATED_BODY()
protected:
	virtual void OnDurationGENaturalRemoved(FActiveGameplayEffectHandle CurrentHandle) const override;
public:
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="冷却GameplayEffect",Category="GameplayEffect|DurationGE")
	TSubclassOf<UGameplayEffect> CooldownGameplayEffectClassRef;
};
