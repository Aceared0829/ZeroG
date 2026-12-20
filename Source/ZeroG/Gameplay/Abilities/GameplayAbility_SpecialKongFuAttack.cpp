// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_SpecialKongFuAttack.h"

#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"
#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/ComboMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

// 检查技能是否可以激活
bool UGameplayAbility_SpecialKongFuAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	// 首先调用父类的CanActivateAbility方法进行基础检查
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	
	// 检查ActorInfo是否有效
	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::CanActivateAbility ActorInfo is invalid"));
		return false;
	}

	// 从参数 ActorInfo 中获取数据
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	if (!Avatar || !Avatar->Implements<UAttackSystemInterface>()) return false;
	const UComboComponent* Combo = IAttackSystemInterface::Execute_GetComboComponent(Avatar);
	if (!Combo || !Combo->SpecialKongFuAttackMontageCurrentToPlay) return false;

	// 检查各种状态标签
	const bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);  // 是否正在闪避
	const bool bIsLightAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackTag);  // 是否正在轻击
	const bool bIsSpecialAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackTag);  // 是否正在切手击
	const bool bIsHeavyAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackEndTag);  // 是否正在重击
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);  // 是否正在技能攻击（武学击、特殊技、易武击）
	const bool bIsSpecialKongFuAttackWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialKongFuAttackWindow);  // 是否在特殊武学击窗口内

	// 1. 如果什么都不做（没有任何攻击和闪避状态），可以直接放
	if (!bIsDodging && !bIsLightAttacking && !bIsSpecialAttacking && !bIsHeavyAttacking && !bIsSkillAttacking)
	{
		return true;
	}

	// 2. 闪避期间：需要检测有没有对应的窗口，有窗口才能释放
	if (bIsDodging && bIsSpecialKongFuAttackWindow)
	{
		return true;
	}
	
	// 3. 在轻击/切手击的情况下：可以直接放并取消轻击/切手击
	if (bIsLightAttacking || bIsSpecialAttacking)
	{
		return true;
	}

	// 4. 在重击/技能击的情况下：需要检测有没有对应窗口
	if ((bIsHeavyAttacking || bIsSkillAttacking) && bIsSpecialKongFuAttackWindow)
	{
		return true;
	}

	// 其他情况不允许释放
	return false;
}

// 选择要播放的蒙太奇动画
void UGameplayAbility_SpecialKongFuAttack::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	GameplayMontage = nullptr;
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::SelectMontageToPlay_Implementation AvatarActor is null"));
		return;
	}

	// 获取连击组件
	if (!AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::SelectMontageToPlay_Implementation AvatarActor does not implement IAttackSystemInterface"));
		return;
	}
	
	ComboComponent = IAttackSystemInterface::Execute_GetComboComponent(AvatarActor);
	if (!ComboComponent.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::SelectMontageToPlay_Implementation ComboComponent is null"));
		return;
	}

	// 特殊武学击不是连击，直接使用配置的蒙太奇数据
	GameplayMontage = ComboComponent->SpecialKongFuAttackMontageCurrentToPlay;
	UE_LOG(LogZeroGCombo, Log, TEXT("[SpecialKongFu::Select] montage=%s"), GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	
	// 处理角色旋转朝向
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(AvatarActor);
	if (!PlayerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::SelectMontageToPlay_Implementation AvatarActor is not a PlayerCharacter"));
		return;
	}
	
	if (PlayerCharacter->CharacterInputState.bWantsToStrafe)
	{
		// 如果玩家是在扫射状态
		FRotator TrueRotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw, 0.0f);
		PlayerCharacter->SetActorRotation(TrueRotation);
	}
	else
	{
		// 如果玩家不是在扫射状态
		
		// 获取Move轴输入的值
		FVector2D MoveInput = UBlueprintFunctionLibrary_GameplayTools::GetInputActionValue_Vector2D(PlayerCharacter->MoveAction);
		if (MoveInput.IsNearlyZero())
		{
			// 如果没有移动输入，则面向控制旋转的方向
			FRotator TrueRotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw, 0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
		else
		{
			// 如果有移动输入，则面向移动输入的方向
			float InputAngle = FMath::Atan2(MoveInput.Y, MoveInput.X) * 180.0f / PI;
			FRotator TrueRotation = FRotator(0.0f, PlayerCharacter->GetControlRotation().Yaw + InputAngle, 0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
	}
}

// 蒙太奇动画开始时调用
void UGameplayAbility_SpecialKongFuAttack::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::OnMontageStarted_Implementation AvatarActor is null"));
		return;
	}
	
	// 验证连击组件
	if (!ComboComponent.IsValid())
	{
		if (!AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
		{
			UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::OnMontageStarted_Implementation AvatarActor does not implement IAttackSystemInterface"));
			return;
		}
		ComboComponent = IAttackSystemInterface::Execute_GetComboComponent(AvatarActor);
		if (!ComboComponent.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_SpecialKongFuAttack::OnMontageStarted_Implementation ComboComponent is invalid"));
			return;
		}
	}

	// 特殊武学击不是连击，不需要管理攻击计数
	// 但需要重置其他连击状态，因为此技能会打断轻击/切手击
	UComboComponent* ComboComponentRef = ComboComponent.Get();
	
	// 储存当前动画蒙太奇播放速率，为卡刀手感做准备
	if (GameplayMontage && AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(AvatarActor, GameplayMontage->MontagePlayData.Rate);
	}
	
	// 设置攻击伤害数值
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

// 蒙太奇动画完成时调用
void UGameplayAbility_SpecialKongFuAttack::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	// 特殊武学击不是连击，动画完成后不需要重置计数
	// 但如果需要重置其他状态可以在这里处理
	if (ComboComponent.IsValid())
	{
		ComboComponent->ResetComboState();
	}
}

// 蒙太奇动画被取消时调用
void UGameplayAbility_SpecialKongFuAttack::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	// 特殊武学击不是连击，被取消时不需要重置计数
}

// 蒙太奇动画被中断时调用
void UGameplayAbility_SpecialKongFuAttack::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	// 蒙太奇动画被打断，可能是开始下一次攻击
}

