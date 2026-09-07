// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "GameplayEffectExecutionCalculation_Attack.generated.h"

/**
 * 
 */
UCLASS()
class ZEROG_API UGameplayEffectExecutionCalculation_Attack : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UGameplayEffectExecutionCalculation_Attack();

protected:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	                                    FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

private:
	static FGameplayEffectAttributeCaptureDefinition GetSourceAttackDef();
	static FGameplayEffectAttributeCaptureDefinition GetSourceAttackBaseValueDef();
	static FGameplayEffectAttributeCaptureDefinition GetTargetDefenseDef();
	static FGameplayEffectAttributeCaptureDefinition GetTargetDamageReductionPercentDef();
	static FGameplayEffectAttributeCaptureDefinition GetTargetHealthDef();
};
