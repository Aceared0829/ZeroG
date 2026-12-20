#include "AnimNotifyState_WeaponDoTrace.h"

#include "AttackNotifyHelpers.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"

void UAnimNotifyState_WeaponDoTrace::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UWeaponComponent* Weapon = ZeroG::AttackNotify::GetWeapon(MeshComp))
	{
		Weapon->BeginWeaponTrace(SwingEffect, ImpactEffect, ImpactScale);
		if (SwordQi.bEnabled)
		{
			Weapon->ReleaseSwordQi(SwordQi);
		}
	}
}

void UAnimNotifyState_WeaponDoTrace::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (UWeaponComponent* Weapon = ZeroG::AttackNotify::GetWeapon(MeshComp))
	{
		Weapon->SetWeaponTraceActive(false);
	}
}
