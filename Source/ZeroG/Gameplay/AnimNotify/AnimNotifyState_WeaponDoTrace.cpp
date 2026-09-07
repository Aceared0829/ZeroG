// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_WeaponDoTrace.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"


void UAnimNotifyState_WeaponDoTrace::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                 float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	// 防御：如果传入的骨骼网格组件为空，记录日志并中止
	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyBegin: MeshComp is null"));
		return;
	}

	// 获取拥有者 Actor（通常是角色或武器持有者）并防御性检查
	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyBegin: OwnerActor is null"));
		return;
	}

	// 防御：确保拥有者实现了武器组件接口，否则无法安全调用接口方法
	if (!OwnerActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyBegin: OwnerActor does not implement UInterface_WeaponComponent"));
		return;
	}

	// 通过接口安全获取 WeaponComponent 引用
	WeaponComp = IAttackSystemInterface::Execute_GetWeaponComponent(OwnerActor);
	if (!WeaponComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyBegin: WeaponComp is null after interface call"));
		return;
	}
	WeaponComp->UpdateAllSocketLocations();
	WeaponComp->ActorsBeHit.Empty();
	WeaponComp->bIsDoingWeaponTrace = true;
	// 激活武器挥动特效（如果有的话）
	if (WeaponComp->CurrentWeapon && WeaponComp->CurrentWeapon->bIsWeaponSwingEffectActive)
	{
		WeaponComp->CurrentWeapon->WeaponSwingEffect->Activate(true);
	}
}

void UAnimNotifyState_WeaponDoTrace::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                               const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	// 获取拥有者 Actor（通常是角色或武器持有者）并防御性检查
	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyBegin: OwnerActor is null"));
		return;
	}

	// 防御：结束时如果没有有效的 WeaponComp，则只记录并返回
	if (!WeaponComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("NotifyEnd: WeaponComp is null"));
		return;
	}
	// 关闭追踪开关，停止每帧射线检测
	WeaponComp->ActorsBeHit.Empty();
	WeaponComp->bIsDoingWeaponTrace = false;
	if (WeaponComp->CurrentWeapon && WeaponComp->CurrentWeapon->bIsWeaponSwingEffectActive)
	{
		WeaponComp->CurrentWeapon->WeaponSwingEffect->Deactivate();
	}
}
