// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayEffectComponent_NotifyDurationGERemoved.h"

#include "GameplayEffect.h"


bool UGameplayEffectComponent_NotifyDurationGERemoved::OnActiveGameplayEffectAdded(
	FActiveGameplayEffectsContainer& ActiveGEContainer, FActiveGameplayEffect& ActiveGE) const
{
	// 获取当前 Effect 的句柄，用于后续识别
	FActiveGameplayEffectHandle CurrentHandle = ActiveGE.Handle;

	// 使用弱指针安全捕获当前组件，防止在异步或特殊清理情况下崩溃
	TWeakObjectPtr WeakSelf(this);

	// 使用 Lambda 绑定。注意：因为是 const 环境，我们需要绑定到 const 成员函数
	ActiveGE.EventSet.OnEffectRemoved.AddLambda([WeakSelf, CurrentHandle](const FGameplayEffectRemovalInfo& RemovalInfo)
	{
		if (WeakSelf.IsValid())
		{
			WeakSelf->HandleEffectRemoved(RemovalInfo, CurrentHandle);
		}
	});

	return true;
}

void UGameplayEffectComponent_NotifyDurationGERemoved::HandleEffectRemoved(
	const FGameplayEffectRemovalInfo& RemovalInfo, const FActiveGameplayEffectHandle& CurrentHandle) const
{
	// 根据是否提前移除（bPrematureRemoval）分发逻辑
	if (RemovalInfo.bPrematureRemoval)
	{
		K2_OnDurationGEPrematureRemoved(CurrentHandle);
		OnDurationGEPrematureRemoved(CurrentHandle);
	}
	else
	{
		K2_OnDurationGENaturalRemoved(CurrentHandle);
		OnDurationGENaturalRemoved(CurrentHandle);
	}
}

void UGameplayEffectComponent_NotifyDurationGERemoved::OnDurationGEPrematureRemoved(
	FActiveGameplayEffectHandle CurrentHandle) const
{
}

void UGameplayEffectComponent_NotifyDurationGERemoved::OnDurationGENaturalRemoved(
	FActiveGameplayEffectHandle CurrentHandle) const
{
}

