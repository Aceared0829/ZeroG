// Copyright ZhaoZining. All Rights Reserved.

/** 对有效且支持连击的 GE Avatar 执行武学状态重置。 */
#include "GameplayEffectComponent_ResetKongFuState.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"

#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Interface/ComboCompInterface.h"

void UGameplayEffectComponent_ResetKongFuState::OnGameplayEffectApplied(FActiveGameplayEffectsContainer& ActiveGEContainer, FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
	Super::OnGameplayEffectApplied(ActiveGEContainer, GESpec, PredictionKey);
	UAbilitySystemComponent* ASC = ActiveGEContainer.Owner;
	AActor* AvatarActor = IsValid(ASC) ? ASC->GetAvatarActor() : nullptr;
	UComboComponent* ComboComp = IComboCompInterface::GetComboComponent(AvatarActor);
	if (!IsValid(ComboComp))
	{
		return;
	}
	ComboComp->ResetKongFuAttackCount();
}
