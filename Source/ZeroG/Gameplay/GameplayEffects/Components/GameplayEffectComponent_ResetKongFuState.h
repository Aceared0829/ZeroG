// Copyright ZhaoZining. All Rights Reserved.

/** 声明 GE 应用时的武学连段重置组件。 */

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectComponent.h"
#include "GameplayEffectComponent_ResetKongFuState.generated.h"

/** 在 Game Thread 的 GE 应用回调中重置 Avatar 的武学连段；Avatar 无效、不支持攻击接口或没有连击组件时不修改任何对象。 */
UCLASS()
class ZEROG_API UGameplayEffectComponent_ResetKongFuState : public UGameplayEffectComponent
{
	GENERATED_BODY()
	
protected:
	virtual void OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer, FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;
};
