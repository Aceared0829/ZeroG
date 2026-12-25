#include "AnimNotify_OnHarmedWeapon.h"

#include "AttackNotifyHelpers.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"

void UAnimNotify_OnHarmedWeapon::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (UWeaponComponent* Weapon = ZeroG::AttackNotify::GetWeapon(MeshComp))
	{
		if (Weapon->WillToEquipWeapon)
		{
			Weapon->CommitWeaponChange(Weapon->WillToEquipWeapon);
		}
	}
}
