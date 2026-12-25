#include "WeaponAttackContribution.h"

#include "AbilitySystemComponent.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Weapon.h"

void FWeaponAttackContribution::Update(AActor& Avatar, UAbilitySystemComponent* ASC, const AWeapon* CurrentWeapon)
{
	if (AppliedASC.Get() != ASC)
	{
		Reset();
	}
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();
	if (!IsValid(ASC) || !ASC->HasAttributeSetForAttribute(AttackAttribute))
	{
		return;
	}
	if (ASC->GetAvatarActor() && ASC->GetAvatarActor() != &Avatar)
	{
		Reset();
		return;
	}

	const float NewWeaponAttack = IsValid(CurrentWeapon) ? CurrentWeapon->GetDamage() : 0.0f;
	const float AttackDelta = NewWeaponAttack - AppliedDamage;
	AppliedASC = ASC;
	AppliedDamage = NewWeaponAttack;
	if (AttackDelta != 0.0f)
	{
		// 只修改基础值中的武器差额，不能把持续 GE 已计算过的 CurrentValue 再写回基础值。
		ASC->SetNumericAttributeBase(AttackAttribute, ASC->GetNumericAttributeBase(AttackAttribute) + AttackDelta);
	}
}

void FWeaponAttackContribution::Reset()
{
	UAbilitySystemComponent* PreviousASC = AppliedASC.Get();
	const float PreviousWeaponAttack = AppliedDamage;
	AppliedASC.Reset();
	AppliedDamage = 0.0f;
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();
	if (IsValid(PreviousASC) && PreviousWeaponAttack != 0.0f && PreviousASC->HasAttributeSetForAttribute(AttackAttribute))
	{
		PreviousASC->SetNumericAttributeBase(AttackAttribute, PreviousASC->GetNumericAttributeBase(AttackAttribute) - PreviousWeaponAttack);
	}
}
