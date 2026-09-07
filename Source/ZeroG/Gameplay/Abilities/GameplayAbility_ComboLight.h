// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayGameplayMontage.h"
#include "GameplayAbility_ComboLight.generated.h"

class UComboComponent;
/**
 * 轻击能力
 */
UCLASS()
class ZEROG_API UGameplayAbility_ComboLight : public UGameplayAbility_PlayGameplayMontage
{
	GENERATED_BODY()

public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

private:
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前连击组件",Category="Combo",meta=(AllowPrivateAccess="true"))
	TObjectPtr<UComboComponent> ComboComponent;
	
public:
	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;
};
