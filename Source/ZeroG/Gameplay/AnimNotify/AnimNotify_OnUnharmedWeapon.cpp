// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotify_OnUnharmedWeapon.h"

#include "Components/SkeletalMeshComponent.h"

#include "GameFramework/Actor.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

void UAnimNotify_OnUnharmedWeapon::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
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
	
	if (WeaponComp->CurrentWeapon)
	{
		//取消武器的本质上，是在播一个动画，等这个动画播到某个时间点了之后，才真正的把武器从角色身上卸下来，所以在这个AnimNotify通知里只是把武器的位置从角色身上卸下来，并没有真正的把武器的状态改成未装备状态
		WeaponComp->CurrentWeapon->AttachToComponent(WeaponComp->GetAttachWeaponMeshComp(), FAttachmentTransformRules::SnapToTargetIncludingScale,
			WeaponComp->CurrentWeapon->UnEquipAttachSocketName);
		WeaponComp->WillToEquipWeapon = nullptr;
		WeaponComp->CurrentWeapon = nullptr;
		ComboComp->UpdateAttackMontage(ComboComp->UnharmedKongFuTag);
		ComboComp->ResetComboState();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("CurrentWeapon is null"));
		return;
	}
	
	WeaponComp->OnUpdateWeapon.Broadcast();
}
