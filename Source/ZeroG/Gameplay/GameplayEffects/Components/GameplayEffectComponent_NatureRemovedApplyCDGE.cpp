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
	TWeakObjectPtr ASC = CurrentHandle.GetOwningAbilitySystemComponent();
	if (CooldownGE&&ASC.IsValid())
	{
		ASC.Get()->ApplyGameplayEffectToSelf(CooldownGE, 1, ASC->MakeEffectContext());
	}
}
