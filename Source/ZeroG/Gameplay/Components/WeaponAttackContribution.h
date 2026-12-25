#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;
class AWeapon;

// Tracks the exact base-value contribution owned by one avatar, including ASC handoff.
class FWeaponAttackContribution
{
public:
	void Update(AActor& Avatar, UAbilitySystemComponent* ASC, const AWeapon* Weapon);
	void Reset();
	bool IsAppliedTo(const UAbilitySystemComponent* ASC) const { return AppliedASC.Get() == ASC; }

private:
	TWeakObjectPtr<UAbilitySystemComponent> AppliedASC;
	float AppliedDamage = 0.f;
};
