// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayEffectComponent_NatureRemovedApplyCDGE.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"

void UGameplayEffectComponent_RemovedApplyCDGE::OnDurationGENaturalRemoved(
	FActiveGameplayEffectHandle CurrentHandle) const
{
	Super::OnDurationGENaturalRemoved(CurrentHandle);
	
	//到时候要激活这个GE
	UGameplayEffect* CooldownGE = CooldownGameplayEffectClassRef ? CooldownGameplayEffectClassRef->GetDefaultObject<UGameplayEffect>() : nullptr;
	// 移除回调触发时 GE 已标记 PendingRemove，仍可从句柄取得原始拥有者。
	UAbilitySystemComponent* ASC = CurrentHandle.GetOwner();
	if (CooldownGE && IsValid(ASC) && ASC->IsOwnerActorAuthoritative())
	{
		ASC->ApplyGameplayEffectToSelf(CooldownGE, 1, ASC->MakeEffectContext());
	}
}
