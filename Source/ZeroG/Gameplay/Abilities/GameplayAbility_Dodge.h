// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbility_PlayMontage.h"

#include "ZeroG/Gameplay/Data/DataAsset_DodgeManager.h"

#include "GameplayAbility_Dodge.generated.h"

class AShadowActor;
class UComboComponent;
/**
 * 逻辑本身是一样的，我们只需要保留一个bool变量，丢到蓝图里面生成两个子类，分别是普通闪避以及完美闪避
 * 普通闪避的前几帧有一个窗口，如果被达到，直接触发完美闪避的效果，完美闪避则没有这个窗口。
 * 但是在普通闪避以及完美闪避的后几帧又有一个窗口，可以再次触发普通闪避，以此类推，玩家可以通过不断地在这个窗口内按闪避键来实现连续闪避，增加角色的机动性和生存能力。
 * 当然再次触发的普通闪避也有一个窗口可以触发完美闪避，以此类推，玩家可以通过不断地在这个窗口内按闪避键来实现连续闪避，增加角色的机动性和生存能力。
 * 完美闪避的整个动画过程中都是无敌的，而普通闪避只有在前几帧有一个窗口是无敌的(被打住，检测是否有 普通闪避+检测标签，如果有，直接触发完美闪避技能，不处罚伤害)。
 */
UCLASS()
class ZEROG_API UGameplayAbility_Dodge : public UGameplayAbility_PlayMontage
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
	
		UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="闪避类型",Category="Dodge",meta=(AllowPrivateAccess="true"))
		EDodgeType DodgeType;
	
		UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="完美闪避生成残影类引用",Category="Dodge",meta=(AllowPrivateAccess="true"))
		TSubclassOf<AShadowActor> ShadowActor;
	
		UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="完美闪避音效",Category="Dodge",meta=(AllowPrivateAccess="true"))
		TObjectPtr<USoundBase> PerfectDodgeSound;

public:
	virtual void SelectMontageToPlay_Implementation() override;

	virtual void OnMontageStarted_Implementation() override;
	virtual void OnMontageComplete_Implementation() override;
	virtual void OnMontageCancelled_Implementation() override;
	virtual void OnMontageInterrupted_Implementation() override;

	void SpawnAvatarShadowForPerfectDodge();
	void PlayPerfectDodgeSound();
};
