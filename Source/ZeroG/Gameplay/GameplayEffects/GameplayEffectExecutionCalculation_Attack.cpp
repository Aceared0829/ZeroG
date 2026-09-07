// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayEffectExecutionCalculation_Attack.h"

#include "Engine/Engine.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"

FGameplayEffectAttributeCaptureDefinition UGameplayEffectExecutionCalculation_Attack::GetSourceAttackDef()
{
	return FGameplayEffectAttributeCaptureDefinition(UAttributeSet_PlayerState::GetAttackAttribute(),
	                                                 EGameplayEffectAttributeCaptureSource::Source, true);
}

FGameplayEffectAttributeCaptureDefinition UGameplayEffectExecutionCalculation_Attack::GetSourceAttackBaseValueDef()
{
	return FGameplayEffectAttributeCaptureDefinition(UAttributeSet_AttackProperty::GetAttackBaseValueAttribute(),
	                                                 EGameplayEffectAttributeCaptureSource::Source, true);
}

FGameplayEffectAttributeCaptureDefinition UGameplayEffectExecutionCalculation_Attack::GetTargetDefenseDef()
{
	return FGameplayEffectAttributeCaptureDefinition(UAttributeSet_PlayerState::GetDefenseAttribute(),
	                                                 EGameplayEffectAttributeCaptureSource::Target, true);
}

FGameplayEffectAttributeCaptureDefinition UGameplayEffectExecutionCalculation_Attack::GetTargetDamageReductionPercentDef()
{
	return FGameplayEffectAttributeCaptureDefinition(UAttributeSet_PlayerState::GetDamageReductionPercentAttribute(),
	                                                 EGameplayEffectAttributeCaptureSource::Target, true);
}

FGameplayEffectAttributeCaptureDefinition UGameplayEffectExecutionCalculation_Attack::GetTargetHealthDef()
{
	return FGameplayEffectAttributeCaptureDefinition(UAttributeSet_PlayerState::GetCurrentHealthAttribute(),
	                                                 EGameplayEffectAttributeCaptureSource::Target, true);
}

UGameplayEffectExecutionCalculation_Attack::UGameplayEffectExecutionCalculation_Attack()
{
	RelevantAttributesToCapture.Add(GetSourceAttackDef());
	RelevantAttributesToCapture.Add(GetSourceAttackBaseValueDef());
	RelevantAttributesToCapture.Add(GetTargetDefenseDef());
	RelevantAttributesToCapture.Add(GetTargetDamageReductionPercentDef());
	RelevantAttributesToCapture.Add(GetTargetHealthDef());
}

void UGameplayEffectExecutionCalculation_Attack::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	Super::Execute_Implementation(ExecutionParams, OutExecutionOutput);

	float SourceAttack = 0.f;
	float SourceAttackBaseValue = 1.f;
	float TargetDefense = 0.f;
	float TargetDamageReductionPercent = 0.f;

	bool bGotSourceAttack = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		GetSourceAttackDef(), FAggregatorEvaluateParameters(), SourceAttack);
	bool bGotSourceAttackBaseValue = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		GetSourceAttackBaseValueDef(),FAggregatorEvaluateParameters(), SourceAttackBaseValue);
	bool bGotTargetDefense = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		GetTargetDefenseDef(), FAggregatorEvaluateParameters(), TargetDefense);
	bool bGotDamageReduction = ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		GetTargetDamageReductionPercentDef(), FAggregatorEvaluateParameters(), TargetDamageReductionPercent);

#if !UE_BUILD_SHIPPING
	if (!bGotSourceAttack) UE_LOG(LogTemp, Warning, TEXT("无法捕获 SourceAttack 属性"));
	if (!bGotSourceAttackBaseValue) UE_LOG(LogTemp, Warning, TEXT("无法捕获 SourceAttackBaseValue 属性"));
	if (!bGotTargetDefense) UE_LOG(LogTemp, Warning, TEXT("无法捕获 TargetDefense 属性"));
	if (!bGotDamageReduction) UE_LOG(LogTemp, Warning, TEXT("无法捕获 TargetDamageReductionPercent 属性"));
#endif

	// 确保伤害减免百分比在合理范围
	TargetDamageReductionPercent = TargetDamageReductionPercent / 100.f; // 转换为小数

	const float RawDamage = SourceAttack - TargetDefense;
	const float FinalDamage = FMath::Max(RawDamage * SourceAttackBaseValue * (1.f - TargetDamageReductionPercent),
	                                     0.f);

#if !UE_BUILD_SHIPPING
	UE_LOG(LogTemp, Verbose, TEXT("SourceAttack: %f, TargetDefense: %f, TargetDamageReductionPercent: %f, CurrentMontagePlayDamageNum: %f, FinalDamage: %f"),
		SourceAttack, TargetDefense, TargetDamageReductionPercent * 100.f, SourceAttackBaseValue, FinalDamage);
#endif
		
	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		UAttributeSet_PlayerState::GetCurrentHealthAttribute(), EGameplayModOp::Additive, -FinalDamage));
}
