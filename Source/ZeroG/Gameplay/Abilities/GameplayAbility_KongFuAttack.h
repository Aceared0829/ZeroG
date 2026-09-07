// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayGameplayMontage.h"
#include "GameplayAbility_KongFuAttack.generated.h"

class UComboComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API UGameplayAbility_KongFuAttack : public UGameplayAbility_PlayGameplayMontage
{
	GENERATED_BODY()
	
public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
									const FGameplayTagContainer* SourceTags = nullptr,
									const FGameplayTagContainer* TargetTags = nullptr,
									FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
protected:
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前连击组件",Category="Combo",meta=(AllowPrivateAccess="true"))
	TWeakObjectPtr<UComboComponent> ComboComponent;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="过程CD Gameplay效果",Category="Combo",meta=(AllowPrivateAccess="true"))
	TSubclassOf<UGameplayEffect> ProcessCDGameplayEffectClassRef;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="真实CD Gameplay效果",Category="Combo",meta=(AllowPrivateAccess="true"))
	TSubclassOf<UGameplayEffect> EndCDGameplayEffectClassRef;
	
	void ApplyProcessCDGameplayEffectToOwner();
	void ForceCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo);
public:
	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;
};
