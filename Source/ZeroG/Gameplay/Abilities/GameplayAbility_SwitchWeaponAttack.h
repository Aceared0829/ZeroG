// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayGameplayMontage.h"
#include "GameplayAbility_SwitchWeaponAttack.generated.h"

class UComboComponent;

/**
 * 易武技：武器间直接 SnapToTarget 瞬移切换 + 播放入场攻击动画
 *
 * - 不经过 EquipWeaponToHand / UnequipCurrentWeapon（跳过拿/放动画）
 * - 空手时基于 LastEquippedWeapon 判断切哪把
 * - 闪避可取消，自由/轻击/切手击可直接放，重击/技能需窗口
 */
UCLASS()
class ZEROG_API UGameplayAbility_SwitchWeaponAttack : public UGameplayAbility_PlayGameplayMontage
{
	GENERATED_BODY()

public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void SelectMontageToPlay_Implementation() override;
	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;

private:
	/** 瞬移切换武器并刷新连招缓存，成功返回 true */
	bool DoWeaponSwap();

	UPROPERTY()
	TWeakObjectPtr<UComboComponent> ComboComponent;
};
