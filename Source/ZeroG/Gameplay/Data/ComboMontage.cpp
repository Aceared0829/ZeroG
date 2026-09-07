// Fill out your copyright notice in the Description page of Project Settings.

#include "ComboMontage.h"

#include "MotionWarpingComponent.h"
#include "LogZeroGCombo.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

UComboMontage::UComboMontage()
	: MotionWarpingMaxDistance(100.0f)
	, AttackMontageDamageNum(1.0f)
{
}

FMontagePlayData UComboMontage::ResolveMontagePlayData() const
{
	// MotionWarpingMaxDistance / AttackMontageDamageNum 现在只存在于 UComboMontage 本类，
	// 不再注入 FMontagePlayData。外部使用者直接读 UComboMontage 的 UPROPERTY 即可。
	return Super::ResolveMontagePlayData();
}

void UComboMontage::AddMotionWarp_Implementation(AActor* OwnerActor)
{
	UE_LOG(LogZeroGCombo, Verbose, TEXT("[ComboMontage::AddWarp] START Montage=%s TaskName=%s"), *GetName(), *MontagePlayData.TaskInstanceName.ToString());

	if (!OwnerActor || !OwnerActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[ComboMontage::AddWarp] OwnerActor invalid or missing IAttackSystemInterface"));
		return;
	}

	UMotionWarpingComponent* MotionWarpingComp = IAttackSystemInterface::Execute_GetMotionWarpingComponent(OwnerActor);
	UAttackBoxComponent* AttackBoxComp = IAttackSystemInterface::Execute_GetAttackBoxComponent(OwnerActor);
	UWeaponComponent* WeaponComp = IAttackSystemInterface::Execute_GetWeaponComponent(OwnerActor);
	UComboComponent* ComboComp = IAttackSystemInterface::Execute_GetComboComponent(OwnerActor);

	if (!MotionWarpingComp || !AttackBoxComp || !WeaponComp)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[ComboMontage::AddWarp] missing component MotionWarp=%s AttackBox=%s Weapon=%s"),
			*GetNameSafe(MotionWarpingComp), *GetNameSafe(AttackBoxComp), *GetNameSafe(WeaponComp));
		return;
	}

	AActor* ClosestActor = AttackBoxComp->GetClosestAngleActor();
	if (!ClosestActor)
	{
		UE_LOG(LogZeroGCombo, Verbose, TEXT("[ComboMontage::AddWarp] no closest target for %s"), *OwnerActor->GetName());
		return;
	}

	const FVector AvatarLocation = OwnerActor->GetActorLocation();
	const FVector ClosestLocation = ClosestActor->GetActorLocation();
	const FVector Direction = (ClosestLocation - AvatarLocation).GetSafeNormal();
	const FRotator TargetRotation = FRotator{ 0.0f, Direction.Rotation().Yaw, 0.0f };

	const float MaxWarpDistanceSq = MotionWarpingMaxDistance * MotionWarpingMaxDistance;
	const float ActualDistanceSq = FVector::DistSquared(AvatarLocation, ClosestLocation);
	if (ActualDistanceSq > MaxWarpDistanceSq)
	{
		UE_LOG(LogZeroGCombo, Verbose, TEXT("[ComboMontage::AddWarp] target out of range dist=%.1f max=%.1f"),
			FMath::Sqrt(ActualDistanceSq), MotionWarpingMaxDistance);
		return;
	}

	const EWeaponType CurrentWeaponType = WeaponComp->CurrentWeapon
		? WeaponComp->CurrentWeapon->KongFuData.WeaponType
		: EWeaponType::None;

	const float MinWarpDistance = ComboComp && ComboComp->MotionWarpingMaxDistanceMap.Contains(CurrentWeaponType)
		? ComboComp->MotionWarpingMaxDistanceMap[CurrentWeaponType]
		: 150.0f;

	const FVector WarpLocation = ClosestLocation - Direction * MinWarpDistance;
	MotionWarpingComp->AddOrUpdateWarpTargetFromLocationAndRotation(
		MontagePlayData.TaskInstanceName, WarpLocation, TargetRotation);

	UE_LOG(LogZeroGCombo, Log, TEXT("[ComboMontage::AddWarp] OK warped to %s dist=%.1f min=%.1f"),
		*ClosestActor->GetName(), FMath::Sqrt(ActualDistanceSq), MinWarpDistance);
}

void UComboMontage::RemoveMotionWarp_Implementation(AActor* OwnerActor)
{
	UE_LOG(LogZeroGCombo, Verbose, TEXT("[ComboMontage::RemoveWarp] TaskName=%s"), *MontagePlayData.TaskInstanceName.ToString());

	if (!OwnerActor || !OwnerActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[ComboMontage::RemoveWarp] OwnerActor invalid or missing IAttackSystemInterface"));
		return;
	}

	UMotionWarpingComponent* MotionWarpingComp = IAttackSystemInterface::Execute_GetMotionWarpingComponent(OwnerActor);
	if (!MotionWarpingComp)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[ComboMontage::RemoveWarp] MotionWarpingComponent null for %s"), *OwnerActor->GetName());
		return;
	}

	MotionWarpingComp->RemoveWarpTarget(MontagePlayData.TaskInstanceName);
}
