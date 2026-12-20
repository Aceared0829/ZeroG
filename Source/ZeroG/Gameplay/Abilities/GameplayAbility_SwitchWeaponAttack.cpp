// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_SwitchWeaponAttack.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "MotionWarpingComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/ComboMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"
#include "ZeroG/Player/ZeroGCharacter.h"

UGameplayAbility_SwitchWeaponAttack::UGameplayAbility_SwitchWeaponAttack()
{
	ActivationOwnedTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Combo.Attack.SwitchWeaponAttack")));
}

namespace
{
	AWeapon* GetSwitchTarget(AActor* Avatar)
	{
		if (!Avatar || !Avatar->Implements<UAttackSystemInterface>()) return nullptr;
		const UWeaponComponent* Weapons = IAttackSystemInterface::Execute_GetWeaponComponent(Avatar);
		if (!Weapons || Weapons->WillToEquipWeapon || !Weapons->GetAttachWeaponMeshComp()) return nullptr;
		AWeapon* First = Weapons->FirstWeapon;
		AWeapon* Second = Weapons->SecondWeapon;
		if (Weapons->CurrentWeapon) return Weapons->CurrentWeapon == First ? Second : First;
		return Weapons->LastEquippedWeapon == First && Second ? Second : (First ? First : Second);
	}
}

bool UGameplayAbility_SwitchWeaponAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] CanActivate: ActorInfo invalid"));
		return false;
	}

	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	const AWeapon* Target = GetSwitchTarget(Avatar);
	if (!IsValid(Target)) return false;
	const UComboComponent* Combo = IAttackSystemInterface::Execute_GetComboComponent(Avatar);
	const UGameplayMontage* Action = Combo ? Combo->FindSwitchAttack(Target->KongFuData.KongFuTypeTag) : nullptr;
	if (!Action || Action->MontagePlayData.MontageToPlay.IsNull()) return false;

	const bool bNeedsWindow = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags) ||
		ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackTag) ||
		ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	return !bNeedsWindow || ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SwitchWeaponAttackWindow);
}

void UGameplayAbility_SwitchWeaponAttack::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	PendingWeapon = GetSwitchTarget(GetAvatarActorFromActorInfo());
	GameplayMontage = nullptr;
	if (!PendingWeapon.IsValid()) return;
	ComboComponent = IAttackSystemInterface::Execute_GetComboComponent(GetAvatarActorFromActorInfo());
	if (!ComboComponent.IsValid()) return;
	GameplayMontage = ComboComponent->FindSwitchAttack(PendingWeapon->KongFuData.KongFuTypeTag);

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon::Select] AvatarActor null"));
		return;
	}

	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(AvatarActor);
	if (!PlayerCharacter)
	{
		return;
	}

	// 朝向：strafe 模式跟控制旋转，否则根据移动输入
	if (PlayerCharacter->CharacterInputState.bWantsToStrafe)
	{
		FRotator Rotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw, 0.0f);
		PlayerCharacter->SetActorRotation(Rotation);
	}
	else
	{
		FVector2D MoveInput = UBlueprintFunctionLibrary_GameplayTools::GetInputActionValue_Vector2D(PlayerCharacter->MoveAction);
		if (MoveInput.IsNearlyZero())
		{
			FRotator Rotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw, 0.0f);
			PlayerCharacter->SetActorRotation(Rotation);
		}
		else
		{
			float InputAngle = FMath::Atan2(MoveInput.Y, MoveInput.X) * 180.0f / PI;
			FRotator Rotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw + InputAngle, 0.0f);
			PlayerCharacter->SetActorRotation(Rotation);
		}
	}
}

// ═══════════════════════════════════════════════════════════
// OnMontageStarted — 卡刀速率 + 伤害倍率
// ═══════════════════════════════════════════════════════════

void UGameplayAbility_SwitchWeaponAttack::OnMontageStarted_Implementation()
{
	// 基类负责唯一一次 CommitAbility，播放成功后再提交装备变化。
	AActor* OwnerAvatar = GetAvatarActorFromActorInfo();
	UWeaponComponent* Weapons = OwnerAvatar && OwnerAvatar->Implements<UAttackSystemInterface>()
		? IAttackSystemInterface::Execute_GetWeaponComponent(OwnerAvatar) : nullptr;
	if (!Weapons || !PendingWeapon.IsValid() || !Weapons->CommitWeaponChange(PendingWeapon.Get()))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	PendingWeapon.Reset();
	Super::OnMontageStarted_Implementation();

	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon::OnStarted] AvatarActor null"));
		return;
	}

	// 储存播放速率（卡刀 stutter 用）
	if (GameplayMontage && AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(AvatarActor, GameplayMontage->MontagePlayData.Rate);
	}

	// 设置伤害倍率
	if (const UComboMontage* ComboM = Cast<UComboMontage>(GameplayMontage))
	{
		UAttributeSet_AttackProperty* AttackPropertyRef = const_cast<UAttributeSet_AttackProperty*>(
			GetAbilitySystemComponentFromActorInfo()->GetSet<UAttributeSet_AttackProperty>());
		if (AttackPropertyRef)
		{
			AttackPropertyRef->SetAttackBaseValue(ComboM->AttackMontageDamageNum);
		}
	}
}

// ═══════════════════════════════════════════════════════════
// OnMontageComplete — 重置连招状态
// ═══════════════════════════════════════════════════════════

void UGameplayAbility_SwitchWeaponAttack::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();

	if (ComboComponent.IsValid())
	{
		ComboComponent->ResetComboState();
	}
}

// ═══════════════════════════════════════════════════════════
// OnMontageCancelled / Interrupted
// ═══════════════════════════════════════════════════════════

void UGameplayAbility_SwitchWeaponAttack::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
}

void UGameplayAbility_SwitchWeaponAttack::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
}
