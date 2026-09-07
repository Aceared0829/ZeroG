// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_UnHarmedWeapon.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"

bool UGameplayAbility_UnHarmedWeapon::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                         const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                         const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HarmedWeapon::CanActivateAbility - Super returned false"));
		return false;
	}
	//父类检查通过之后，检查是否可以进行轻攻击攻击
	//如果此时没有进行任何攻击那么一定可以进行轻攻击
	//如果当前正在进行轻攻击连击，那么检查当前是否挂载了轻攻击窗口的标签，如果挂载了也可以进行攻击
	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		// 此时 ActorInfo 可能不完整，直接返回 false，避免空指针崩溃
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::CanActivateAbility ActorInfo is invalid"));
		return false;
	}
	return true;
}

void UGameplayAbility_UnHarmedWeapon::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	AActor* AvatarActor = CurrentActorInfo->AvatarActor.Get();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HarmedWeapon::SelectMontageToPlay_Implementation - AvatarActor is null"));
		return;
	}
	WeaponCompRef = AvatarActor->GetComponentByClass<UWeaponComponent>();
	if (!WeaponCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HarmedWeapon::SelectMontageToPlay_Implementation - WeaponComponent not found"));
		return;
	}
	//判断一下将要绑定的这个武器在没有使用的时候，装备到了哪个身上哪个位置上，根据这个位置来选择播放哪个蒙太奇动画
	EWeaponType WeaponType = WeaponCompRef->CurrentWeapon->KongFuData.WeaponType;
	if (UAnimMontage* MontageToPlay = MontageMap.Find(WeaponType)?MontageMap[WeaponType]:nullptr)
	{
		MontagePlayData.MontageToPlay = MontageToPlay;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HarmedWeapon::SelectMontageToPlay_Implementation - No montage found for AttachLocation: %d"), static_cast<int32>(WeaponType));
	}
}

void UGameplayAbility_UnHarmedWeapon::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
}

void UGameplayAbility_UnHarmedWeapon::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
}

void UGameplayAbility_UnHarmedWeapon::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
}

void UGameplayAbility_UnHarmedWeapon::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
}
