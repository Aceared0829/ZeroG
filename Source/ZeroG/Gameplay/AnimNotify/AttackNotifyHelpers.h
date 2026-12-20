#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

// 通知对象会被多个角色共享，每次只解析当前 Mesh 的拥有者。
namespace ZeroG::AttackNotify
{
	inline AActor* GetOwner(USkeletalMeshComponent* Mesh)
	{
		AActor* Owner = IsValid(Mesh) ? Mesh->GetOwner() : nullptr;
		return IsValid(Owner) && Owner->Implements<UAttackSystemInterface>() ? Owner : nullptr;
	}

	inline UWeaponComponent* GetWeapon(USkeletalMeshComponent* Mesh)
	{
		AActor* Owner = GetOwner(Mesh);
		return Owner ? IAttackSystemInterface::Execute_GetWeaponComponent(Owner) : nullptr;
	}

	inline UHitDetectionComponent* GetDetection(USkeletalMeshComponent* Mesh)
	{
		AActor* Owner = GetOwner(Mesh);
		return Owner ? IAttackSystemInterface::Execute_GetHitDetectionComponent(Owner) : nullptr;
	}
}
