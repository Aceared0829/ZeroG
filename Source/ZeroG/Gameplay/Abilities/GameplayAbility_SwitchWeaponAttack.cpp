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

// ═══════════════════════════════════════════════════════════
// CanActivateAbility — 状态 / 窗口 / CD 检查
// ═══════════════════════════════════════════════════════════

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

	const bool bIsDodging       = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);
	const bool bIsLightAttack   = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackTag);
	const bool bIsSpecialAttack = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackTag);
	const bool bIsHeavyAttack   = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackEndTag);
	const bool bIsSkillAttack   = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	const bool bIsSwitchWindow  = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SwitchWeaponAttackWindow);

	// 1. 空闲状态 → 直接放
	if (!bIsDodging && !bIsLightAttack && !bIsSpecialAttack && !bIsHeavyAttack && !bIsSkillAttack)
	{
		return true;
	}

	// 2. 闪避中 → 需要易武窗口
	if (bIsDodging && bIsSwitchWindow)
	{
		return true;
	}

	// 3. 轻击/切手击 → 可以直接打断
	if (bIsLightAttack || bIsSpecialAttack)
	{
		return true;
	}

	// 4. 重击/技能击 → 需要易武窗口
	if ((bIsHeavyAttack || bIsSkillAttack) && bIsSwitchWindow)
	{
		return true;
	}

	return false;
}

// ═══════════════════════════════════════════════════════════
// ActivateAbility — 消耗资源 → 瞬移切换 → 选蒙太奇 → 播放
// ═══════════════════════════════════════════════════════════

void UGameplayAbility_SwitchWeaponAttack::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] CommitAbility FAILED"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	if (!DoWeaponSwap())
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] DoWeaponSwap FAILED — no valid target"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	// ★ 直接复用 DoWeaponSwap 中已缓存的 ComboComponent，不再重复 Cast
	if (ComboComponent.IsValid())
	{
		GameplayMontage = ComboComponent->SwitchWeaponAttackMontageCurrentToPlay;
	}

	if (!GameplayMontage)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] no SwitchWeaponAttack montage — weapon swapped but no anim"));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[SwitchWeapon] weapon swapped, montage=%s"), *GameplayMontage->GetName());

	// 父类接管播放链：LoadSynchronous 兜底 → PlayMontageAndWait → MotionWarp → OnMontageStarted
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

// ═══════════════════════════════════════════════════════════
// SelectMontageToPlay — 角色朝向处理
// ═══════════════════════════════════════════════════════════

void UGameplayAbility_SwitchWeaponAttack::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();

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

// ═══════════════════════════════════════════════════════════
// DoWeaponSwap — 瞬移切换武器
// ═══════════════════════════════════════════════════════════

bool UGameplayAbility_SwitchWeaponAttack::DoWeaponSwap()
{
	AActor* Avatar = CurrentActorInfo->AvatarActor.Get();
	if (!Avatar) return false;

	IAttackSystemInterface* AttackInterface = Cast<IAttackSystemInterface>(Avatar);
	if (!AttackInterface) return false;

	UWeaponComponent* WeaponComp = AttackInterface->GetWeaponComponent_Implementation();
	if (!WeaponComp) return false;

	// 缓存 ComboComponent
	if (!ComboComponent.IsValid())
	{
		ComboComponent = AttackInterface->GetComboComponent_Implementation();
	}

	AWeapon* Current = WeaponComp->CurrentWeapon.Get();
	AWeapon* First   = WeaponComp->FirstWeapon.Get();
	AWeapon* Second  = WeaponComp->SecondWeapon.Get();

	// ═══ 决策 ═══
	AWeapon* Target = nullptr;
	if (Current)
	{
		Target = (Current == First) ? Second : First;
	}
	else
	{
		AWeapon* Last = WeaponComp->LastEquippedWeapon.Get();
		if (Last == First)
			Target = Second ? Second : First;
		else if (Last == Second)
			Target = First ? First : Second;
		else
			Target = First ? First : Second;
	}

	if (!Target)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] no valid target"));
		return false;
	}

	// ═══ 瞬移 ═══
	USkeletalMeshComponent* Mesh = WeaponComp->GetAttachWeaponMeshComp();
	if (!Mesh)
	{
		UE_LOG(LogZeroGCombo, Warning, TEXT("[SwitchWeapon] no attach mesh"));
		return false;
	}

	if (Current)
	{
		Current->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetIncludingScale, Current->UnEquipAttachSocketName);
		UE_LOG(LogZeroGCombo, Log, TEXT("[SwitchWeapon] %s → snap to '%s'"), *Current->GetName(), *Current->UnEquipAttachSocketName.ToString());
	}

	Target->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetIncludingScale, Target->EquipAttachSocketName);
	UE_LOG(LogZeroGCombo, Log, TEXT("[SwitchWeapon] %s → snap to '%s'"), *Target->GetName(), *Target->EquipAttachSocketName.ToString());

	// ═══ 状态 ═══
	WeaponComp->CurrentWeapon = Target;
	WeaponComp->LastEquippedWeapon = Target;

	if (ComboComponent.IsValid())
	{
		ComboComponent->UpdateAttackMontage(Target->KongFuData.KongFuTypeTag);
	}

	if (AZeroGCharacter* Character = Cast<AZeroGCharacter>(Avatar))
	{
		Character->OnUpdateWeapon();
	}

	UE_LOG(LogZeroGCombo, Log, TEXT("[SwitchWeapon] swap complete: %s → %s (tag=%s)"),
		Current ? *Current->GetName() : TEXT("None"),
		*Target->GetName(),
		*Target->KongFuData.KongFuTypeTag.ToString());

	return true;
}
