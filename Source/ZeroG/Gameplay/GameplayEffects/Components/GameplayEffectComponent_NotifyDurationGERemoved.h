// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectComponent.h"
#include "GameplayEffectTypes.h"
#include "GameplayEffectComponent_NotifyDurationGERemoved.generated.h"

/**
 * 用于监听 Duration 类型 GameplayEffect 的移除事件。
 * 当效果被移除时，会根据 bPrematureRemoval 区分为“提前移除”或“自然结束”。
 * 组件分别分发到蓝图事件与 C++ 虚函数，便于在不同层实现自定义逻辑。
 */
UCLASS(Abstract, Blueprintable, ClassGroup=(ZeroG), meta=(BlueprintSpawnableComponent), DisplayName="DurationGE移除通知组件")
class ZEROG_API UGameplayEffectComponent_NotifyDurationGERemoved : public UGameplayEffectComponent
{
	GENERATED_BODY()

protected:
	virtual bool OnActiveGameplayEffectAdded(FActiveGameplayEffectsContainer& ActiveGEContainer,
	                                         FActiveGameplayEffect& ActiveGE) const override;

public:
	void HandleEffectRemoved(const FGameplayEffectRemovalInfo& RemovalInfo,
	                         const FActiveGameplayEffectHandle& CurrentHandle) const;

	UFUNCTION(BlueprintImplementableEvent, DisplayName="DurationGE主动移除事件", Category="GameplayEffect|DurationGE")
	void K2_OnDurationGEPrematureRemoved(FActiveGameplayEffectHandle CurrentHandle) const;
	virtual void OnDurationGEPrematureRemoved(FActiveGameplayEffectHandle CurrentHandle) const;

	UFUNCTION(BlueprintImplementableEvent, DisplayName="DurationGE自然移除事件", Category="GameplayEffect|DurationGE")
	void K2_OnDurationGENaturalRemoved(FActiveGameplayEffectHandle CurrentHandle) const;
	virtual void OnDurationGENaturalRemoved(FActiveGameplayEffectHandle CurrentHandle) const;
};
