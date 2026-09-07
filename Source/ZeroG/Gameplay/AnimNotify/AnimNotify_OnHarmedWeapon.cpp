// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotify_OnHarmedWeapon.h"

#include "Components/SkeletalMeshComponent.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

void UAnimNotify_OnHarmedWeapon::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                        const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("AnimNotify_OnUpdateWeapon: MeshComp is null"));
		return;
	}
	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("OwnerActor is null"));
		return;
	}
	if (!OwnerActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("OwnerActor does not implement UInterface_WeaponComponent"));
		return;
	}
	UWeaponComponent* WeaponComp = IAttackSystemInterface::Execute_GetWeaponComponent(OwnerActor);
	if (!WeaponComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("WeaponComponent not found on OwnerActor"));
		return;
	}
	UComboComponent* ComboComp = OwnerActor->FindComponentByClass<UComboComponent>();
	if (!ComboComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("ComboComponent not found on OwnerActor"));
		return;
	}
	
	//检测这个是否存在
	if (WeaponComp->WillToEquipWeapon)
	{
		//如果存在的话就把这个武器绑定到角色的对应位置上
		WeaponComp->WillToEquipWeapon->AttachToComponent(WeaponComp->GetAttachWeaponMeshComp(),
		                                                 FAttachmentTransformRules::SnapToTargetIncludingScale,
		                                                 WeaponComp->WillToEquipWeapon->EquipAttachSocketName);
		ComboComp->UpdateAttackMontage(WeaponComp->WillToEquipWeapon->KongFuData.KongFuTypeTag);
		WeaponComp->CurrentWeapon = WeaponComp->WillToEquipWeapon;
		WeaponComp->WillToEquipWeapon = nullptr;
		ComboComp->ResetComboState();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("WillToEquipWeapon is null"));
		return;
	}
	
	WeaponComp->OnUpdateWeapon.Broadcast();
}
