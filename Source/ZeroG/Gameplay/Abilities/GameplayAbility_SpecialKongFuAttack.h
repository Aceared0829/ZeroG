// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayGameplayMontage.h"
#include "GameplayAbility_SpecialKongFuAttack.generated.h"

class UComboComponent;
/**
 * 特殊武学击能力类
 * 
 * 特点：
 * - 不是连击，每次释放都是单独的攻击
 * - 闪避时需要窗口才能释放
 * - 在轻击/切手击时可以直接释放并打断
 * - 在重击/技能击时需要窗口才能释放
 * - 空闲状态可以直接释放
 */
UCLASS()
class ZEROG_API UGameplayAbility_SpecialKongFuAttack : public UGameplayAbility_PlayGameplayMontage
{
	GENERATED_BODY()
public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
									const FGameplayTagContainer* SourceTags = nullptr,
									const FGameplayTagContainer* TargetTags = nullptr,
									FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

private:
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前连击组件",Category="Combo",meta=(AllowPrivateAccess="true"))
	TWeakObjectPtr<UComboComponent> ComboComponent;
	
public:
	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;
};
