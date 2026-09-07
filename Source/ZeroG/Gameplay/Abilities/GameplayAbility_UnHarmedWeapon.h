// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayMontage.h"

#include "Abilities/GameplayAbility.h"

#include "ZeroG/Gameplay/Weapon.h"

#include "GameplayAbility_UnHarmedWeapon.generated.h"

class UWeaponComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API UGameplayAbility_UnHarmedWeapon : public UGameplayAbility_PlayMontage
{
	GENERATED_BODY()

public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HarmedWeapon")
	TMap<EWeaponType, UAnimMontage*> MontageMap;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="Combo", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWeaponComponent> WeaponCompRef;

public:
	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;
};
