#include "AnimNotify_OnUnharmedWeapon.h"

#include "AttackNotifyHelpers.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"

void UAnimNotify_OnUnharmedWeapon::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (UWeaponComponent* Weapon = ZeroG::AttackNotify::GetWeapon(MeshComp))
	{
		Weapon->CommitWeaponChange(nullptr);
	}
}
