// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"

#include "Animation/AnimMontage.h"

#include "Components/ActorComponent.h"

#include "Engine/StreamableManager.h"

#include "ZeroG/Boss/Data/DataAsset_BossComboOfMontage.h"

#include "BossAttackComponent.generated.h"


class ACharacterBase;
class UGameplayMontage;
class UDataAsset_BossComboOfMontage;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBossAttackFinished, bool /*bSucceeded*/);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ZEROG_API UBossAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UBossAttackComponent();

	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="所引用的Boss攻击蒙太奇数据资产",Category="Boss攻击组件")
	TSoftObjectPtr<UDataAsset_BossComboOfMontage> BossAttackDataAsset;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="Boss攻击技能类引用",Category="Boss攻击组件")
	TSubclassOf<UGameplayAbility> BossAttackAbilityClass;

	// Called when the game starts
	virtual void BeginPlay() override;

	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/** 随机获取一个已实例化的 Boss 攻击蒙太奇（新架构） */
	UFUNCTION(DisplayName="随机获取一个Boss攻击蒙太奇",Category="Boss攻击组件")
	UGameplayMontage* GetRandomBossAttackMontage() const;
	
	UFUNCTION(DisplayName="攻击",Category="Boss攻击组件")
	bool Attack();

	FOnBossAttackFinished& OnAttackFinished()
	{
		return AttackFinishedDelegate;
	}

	void NotifyAttackFinished(bool bSucceeded);

	void InitializeASCRef(UAbilitySystemComponent* InASC)
	{
		AbilitySystemComponent = InASC;
	}

private:
	void PreLoadBossComboAsset() const;
	/** 二级预加载：收集所有 UGameplayMontage 实例内部的 TSoftObjectPtr<UAnimMontage> 并异步加载 */
	void PreLoadBossAnimationAssets() const;
	
	/** 资产是否已全部就绪（DataAsset + BP 类 + UAnimMontage） */
	mutable bool bBossAssetsReady = false;

	/** 动画预加载是否已完成（用于在 GetRandom 中区分"动画还在异步加载"和"真的没加载"） */
	mutable bool bBossAnimationsPreloaded = false;
	
	/**
	 * 持有异步加载句柄，防止 GC 回收已预载的 UAnimMontage 资产。
	 * ★ 关键 ★ 不持有 handle 会导致 RequestAsyncLoad 完成后
	 * 动画资产的引用计数归零 → GC 回收 → 下次 TSoftObjectPtr::Get()
	 * 触发同步阻塞加载 → 卡顿。
	 * @see PreLoadBossAnimationAssets
	 */
	mutable TSharedPtr<FStreamableHandle> CachedBossStreamableHandle;
	
	float CurrentAttackDamageValue = 1.0f;
	
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	FOnBossAttackFinished AttackFinishedDelegate;

	/** 加载时间线基准（BeginPlay 时间戳） */
	double BeginPlayTimestamp_Boss = 0.0;

	/** 资产加载超时保护：超过此时间仍未就绪，走同步加载兜底确保 Boss 能攻击 */
	static constexpr double BossAssetLoadTimeoutSeconds = 4.0;
public:
	float GetCurrentAttackDamageValue() const { return CurrentAttackDamageValue; }
	void SetCurrentAttackDamageValue(const float& InValue) {CurrentAttackDamageValue = InValue;}
	
};
