// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"

#include "ZeroG/Gameplay/Data/GameplayMontage.h"

#include "GameplayAbility_PlayGameplayMontage.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGameplayMontagePlayDelegate);

/**
 * 基于 UGameplayMontage 的蒙太奇播放 GA（新架构）
 *
 * 与 UGameplayAbility_PlayMontage 的区别：
 * - 旧：直接存储 FMontagePlayData（硬引用 UAnimMontage*）
 * - 新：存储 UGameplayMontage*（软引用包装器），ActivateAbility 时调用 ResolveMontagePlayData() 解析
 */
UCLASS()
class ZEROG_API UGameplayAbility_PlayGameplayMontage : public UGameplayAbility
{
	GENERATED_BODY()

private:
	friend struct FZeroGMontagePlayback;
	TWeakObjectPtr<class UAbilityTask_PlayMontageAndWait> PlaybackTask;
	uint64 PlaybackSerial = 0;


public:
	UGameplayAbility_PlayGameplayMontage();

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

	/**
	 * PR3: 服务器端 TargetData 接收回调。
	 * 由 ASC::AbilityTargetDataSetDelegate(SpecHandle, PredKey) 在客户端上报命中数据到达时触发。
	 * 提取 FHitResult，调用 AZeroGCharacter::ServerProcessReceivedHit 进行校验+结算。
	 */
	UFUNCTION()
	void OnTargetDataReplicated(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ApplicationTag);

public:
	/** 存储 UGameplayMontage 实例（子类在 SelectMontageToPlay 中赋值） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Montage")
	TObjectPtr<UGameplayMontage> GameplayMontage;

	/** 能力激活前选择要播放的蒙太奇（子类重写，赋值 GameplayMontage） */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability|Montage")
	void SelectMontageToPlay();
	virtual void SelectMontageToPlay_Implementation();

	/** 蒙太奇开始播放时执行 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability|Montage")
	void OnMontageStarted();
	virtual void OnMontageStarted_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnGameplayMontagePlayDelegate OnMontageStartedDelegate;

	/** 蒙太奇播放完成时的回调 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability|Montage")
	void OnMontageComplete();
	virtual void OnMontageComplete_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnGameplayMontagePlayDelegate OnMontageCompleteDelegate;

	/** 蒙太奇被取消时的回调 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability|Montage")
	void OnMontageCancelled();
	virtual void OnMontageCancelled_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnGameplayMontagePlayDelegate OnMontageCancelledDelegate;

	/** 蒙太奇被打断时的回调 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability|Montage")
	void OnMontageInterrupted();
	virtual void OnMontageInterrupted_Implementation();
	UPROPERTY(BlueprintAssignable)
	FOnGameplayMontagePlayDelegate OnMontageInterruptedDelegate;
};
