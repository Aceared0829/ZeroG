// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_HeavyAttackStart.h"

#include "AbilitySystemComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"

#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

bool UGameplayAbility_HeavyAttackStart::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                           const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                           const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	//首先调用父类的CanActivateAbility方法进行基础检查，如果不行则直接返回false
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	
	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		// 此时 ActorInfo 可能不完整，直接返回 false，避免空指针崩溃
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::CanActivateAbility ActorInfo is invalid"));
		return false;
	}
	
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	
	// 此时 ASC 一定有效，因为我们在上面检查过了
	
	// 3. 检测当前是否有任何攻击状态标签
	const bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);
	const bool bIsAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_ComboAttackTags);
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	
	//如果现在是吧，正在进行攻击/闪避，不管是轻攻击还是切手击，只有没有进行任何攻击的时候，才可以进行重攻击
	if (bIsAttacking||bIsSkillAttacking||bIsDodging)
	{
		return false;
	}
	
	return true;
}

void UGameplayAbility_HeavyAttackStart::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation AvatarActor is null"));
		return;
	}

	//获取连击组件,如果没有连击组件则直接返回
	ComboComponent = AvatarActor->FindComponentByClass<UComboComponent>();
	if (!ComboComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation ComboComponent is null"));
		return;
	}
	
	//选择重攻击的蒙太奇动画
	GameplayMontage = ComboComponent->HeavyAttackStartMontageCurrentToPlay;
	UE_LOG(LogZeroGCombo, Log, TEXT("[HeavyStart::Select] montage=%s"), GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	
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

void UGameplayAbility_HeavyAttackStart::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	
	//重攻击开始后，重置连击状态，因为重攻击是单独的一套连击体系，可能该函数毫无作用，但是以防万一
	ComboComponent->ResetComboState();
	
	if (GameplayMontage && GetAvatarActorFromActorInfo()->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(GetAvatarActorFromActorInfo(), GameplayMontage->MontagePlayData.Rate);
	}
}

void UGameplayAbility_HeavyAttackStart::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGameplayAbility_HeavyAttackStart::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGameplayAbility_HeavyAttackStart::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
