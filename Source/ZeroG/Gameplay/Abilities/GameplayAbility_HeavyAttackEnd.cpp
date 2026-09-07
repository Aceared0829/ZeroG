// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_HeavyAttackEnd.h"

#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/ComboMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Player/ZeroGCharacter.h"

bool UGameplayAbility_HeavyAttackEnd::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                         const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                         const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	//首先调用父类的CanActivateAbility方法进行基础检查，如果不行则直接返回false
	// 1. 首先调用父类检查
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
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

	//看看当前是不是在重击蓄力的状态下，此时有没有窗口都无所谓了，松开按键尝试进行重击结束动作
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	bool bInHeavyCharge = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackLoopTag);
	bool bInHeavyStart = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackStartTag);
	if (!bInHeavyCharge&&!bInHeavyStart)
	{
		return false;
	}
	return true;
}

void UGameplayAbility_HeavyAttackEnd::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	//在结束能力时，移除所有的重攻击相关标签
	if (!ActorInfo || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("ActorInfo is NULL"));
	}
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	ASC->SetLooseGameplayTagCount(FComboGameplayTag::TAG_HeavyAttackStartTag,0);
	ASC->SetLooseGameplayTagCount(FComboGameplayTag::TAG_HeavyAttackLoopTag,0);
	ASC->SetLooseGameplayTagCount(FComboGameplayTag::TAG_HeavyAttackEndTag,0);
}

void UGameplayAbility_HeavyAttackEnd::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HeavyAttackEnd::SelectMontageToPlay_Implementation AvatarActor is null"));
		return;
	}
	//获取连击组件,如果没有连击组件则直接返回
	ComboComponent = AvatarActor->FindComponentByClass<UComboComponent>();
	if (!ComboComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HeavyAttackEnd::SelectMontageToPlay_Implementation ComboComponent is null"));
		return;
	}
	//直接选择重攻击结束的蒙太奇动画
	GameplayMontage = ComboComponent->HeavyAttackReleaseMontageCurrentToPlay;
	UE_LOG(LogZeroGCombo, Log, TEXT("[HeavyEnd::Select] montage=%s"), GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(AvatarActor);
	if (!PlayerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation AvatarActor is not a PlayerCharacter"));
		return;
	}
	if (PlayerCharacter->CharacterInputState.bWantsToStrafe)
	{
		//如果玩家是在扫射状态
		FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw,0.0f);
		PlayerCharacter->SetActorRotation(TrueRotation);
	}
	else
	{
		//如果玩家不是在扫射状态
		
		//获取Move轴输入的值
		FVector2D MoveInput = UBlueprintFunctionLibrary_GameplayTools::GetInputActionValue_Vector2D(PlayerCharacter->MoveAction);
		if (MoveInput.IsNearlyZero())
		{
			//如果没有移动输入，则面向控制旋转的方向
			FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw,0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
		else
		{
			//如果有移动输入，则面向移动输入的方向
			float InputAngle = FMath::Atan2(MoveInput.Y, MoveInput.X) * 180.0f / PI;
			FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw + InputAngle,0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
	}
}

void UGameplayAbility_HeavyAttackEnd::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	
	//在重攻击结束时，重置连击状态
	ComboComponent->ResetComboState();
	if (GameplayMontage && GetAvatarActorFromActorInfo()->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(GetAvatarActorFromActorInfo(), GameplayMontage->MontagePlayData.Rate);
	}
	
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

void UGameplayAbility_HeavyAttackEnd::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGameplayAbility_HeavyAttackEnd::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGameplayAbility_HeavyAttackEnd::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
