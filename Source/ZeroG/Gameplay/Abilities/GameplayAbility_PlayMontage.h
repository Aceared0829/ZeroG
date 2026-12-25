// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"

#include "ZeroG/Gameplay/Data/MontageData.h"

#include "GameplayAbility_PlayMontage.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMontagePlayDelegate);

UCLASS()
class ZEROG_API UGameplayAbility_PlayMontage : public UGameplayAbility
{
	GENERATED_BODY()

private:
	friend struct FZeroGMontagePlayback;
	TWeakObjectPtr<class UAbilityTask_PlayMontageAndWait> PlaybackTask;
	uint64 PlaybackSerial = 0;

public:
	UGameplayAbility_PlayMontage();
	
	UFUNCTION(BlueprintNativeEvent, Category="Ability|Montage")
	void AddMotionWarp();
	virtual void AddMotionWarp_Implementation();
	
	UFUNCTION(BlueprintNativeEvent, Category="Ability|Montage")
	void RemoveMotionWarp();
	virtual void RemoveMotionWarp_Implementation();
	
protected:
	virtual void PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                         const FGameplayAbilityActivationInfo ActivationInfo,
	                         FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	                         const FGameplayEventData* TriggerEventData = nullptr) override;
	
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility,
	                        bool bWasCancelled) override;
public:
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="当前要播放的动画蒙太奇及其相关数据",Category="Montage")
	FMontagePlayData MontagePlayData;
	
	/*能力开始前要选择当前要播放的蒙太奇动画*/
	UFUNCTION(BlueprintNativeEvent,BlueprintCallable, Category="Ability|Montage")
	void SelectMontageToPlay();
	virtual void SelectMontageToPlay_Implementation();
	
	/*蒙太奇开始播放时执行的操作*/
	UFUNCTION(BlueprintNativeEvent,BlueprintCallable, Category="Ability|Montage")
	void OnMontageStarted();
	virtual void OnMontageStarted_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnMontagePlayDelegate OnMontageStartedDelegate;

	/*蒙太奇播放完成时的回调*/
	UFUNCTION(BlueprintNativeEvent,BlueprintCallable, Category="Ability|Montage")
	void OnMontageComplete();
	virtual void OnMontageComplete_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnMontagePlayDelegate OnMontageCompleteDelegate;

	/*蒙太奇混合取消时触发的回调*/
	UFUNCTION(BlueprintNativeEvent,BlueprintCallable, Category="Ability|Montage")
	void OnMontageCancelled();
	virtual void OnMontageCancelled_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnMontagePlayDelegate OnMontageCancelledDelegate;

	/*蒙太奇混合终端时的回调*/
	UFUNCTION(BlueprintNativeEvent,BlueprintCallable, Category="Ability|Montage")
	void OnMontageInterrupted();
	virtual void OnMontageInterrupted_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnMontagePlayDelegate OnMontageInterruptedDelegate;
};
