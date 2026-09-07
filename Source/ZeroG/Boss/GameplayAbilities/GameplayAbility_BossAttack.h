// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ZeroG/Gameplay/Abilities/GameplayAbility_PlayGameplayMontage.h"
#include "GameplayAbility_BossAttack.generated.h"

class UBossAttackComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API UGameplayAbility_BossAttack : public UGameplayAbility_PlayGameplayMontage
{
	GENERATED_BODY()
public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
	TWeakObjectPtr<UBossAttackComponent> BossAttackComp;
	
	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;
};
