// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_ComboLight.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

#include "GameplayAbility_HeavyAttackEnd.h"
#include "MotionWarpingComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/ComboMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Player/ZeroGCharacter.h"


bool UGameplayAbility_ComboLight::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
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

	// 从参数 ActorInfo 中获取数据
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	// 此时 ASC 一定有效，因为我们在上面检查过了
	
	
	const bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);
	const bool bIsAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_ComboAttackTags);
	const bool bInLightWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackWindow);
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	
	
	// 3. 检测当前是否有任何攻击状态标签

	// 如果当前没有进行任何攻击与闪避，则可以进行轻攻击
	if (!bIsAttacking&&!bIsDodging&&!bIsSkillAttacking)
	{
		return true;
	}
	
	// 如果正在进行攻击或者闪避，并且在轻攻击窗口内，那么也可以进行轻攻击连击
	if ((bIsDodging||bIsAttacking||bIsSkillAttacking)&&bInLightWindow)
	{
		return true;
	}
	
	return false;
}

void UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation()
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
	
	int32 CurrentLightAttackCount = ComboComponent->LightAttackCount;
	//根据当前的轻攻击段数选择不同的蒙太奇动画
	if (CurrentLightAttackCount<0||CurrentLightAttackCount>=ComboComponent->LightAttackMontagesCurrentToPlay.Num())
	{
		//如果当前的轻攻击段数不合法，则重置为0
		ComboComponent->LightAttackCount = 0;
		CurrentLightAttackCount = 0;
	}
	
	//如果轻攻击此时不可以连续，则强制将攻击段数将重新开始，设置为第0段攻击段数
	//也就是重新开始连击，如果轻攻击仍然可以连续，则保持当前的攻击段数不变
	if (!ComboComponent->bIsLightAttackContinuous)
	{
		ComboComponent->LightAttackCount = 0;
		CurrentLightAttackCount = 0;
		ComboComponent->bIsLightAttackContinuous = true; //重置为可以连续攻击
	}
	
	//攻击段数0，攻击了一下 Count 为1   连击第二次 ，读取Count 为一， 播放第二段动画，索引为1
	//攻击段数1，攻击了一下 Count 为2   连击第三次 ，读取Count 为二， 播放第三段动画，索引为2
	//比方说第五段时最后一次，此时读取攻击段数是4，播放第五段动画，索引为4
	if (ComboComponent->LightAttackMontagesCurrentToPlay.IsValidIndex(CurrentLightAttackCount))
	{
		GameplayMontage = ComboComponent->LightAttackMontagesCurrentToPlay[CurrentLightAttackCount];
		UE_LOG(LogZeroGCombo, Log, TEXT("[ComboLight::Select] idx=%d/%d montage=%s"),
			CurrentLightAttackCount, ComboComponent->LightAttackMontagesCurrentToPlay.Num(),
			GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
		
	}
	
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

void UGameplayAbility_ComboLight::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	if (!ComboComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::OnMontageStarted_Implementation ComboComponent is null"));
		return;
	}
	//增加轻攻击段数
	ComboComponent->LightAttackCount++;
	
	//在增加攻击段数之前，如果当前的轻攻击段数没有达到最大值，则增加段数
	//如果达到了最大值,或者说进行的已经是最后一段攻击了，攻击段数清0
	if (ComboComponent->LightAttackCount==ComboComponent->LightAttackMontagesCurrentToPlay.Num())
	{
		ComboComponent->bIsLightAttackContinuous = false;
		ComboComponent->bIsSpecialAttackContinuous = false;
		return;
	}
	
	ComboComponent->bIsLightAttackContinuous = true;
	ComboComponent->bIsSpecialAttackContinuous = true;
	
	//蒙太奇动画开始之后，储存当前动画蒙太奇播放速率，为卡刀手感做准备
	UWeaponComponent* WeaponComponent = GetAvatarActorFromActorInfo()->FindComponentByClass<UWeaponComponent>();
	if (!WeaponComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HeavyAttackEnd::OnMontageStarted_Implementation WeaponComponent is null"));
		return;
	}
	
	//蒙太奇动画开始之后，储存当前动画蒙太奇播放速率，为卡刀手感做准备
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

void UGameplayAbility_ComboLight::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	//蒙太奇动画播完了，重置轻攻击段数
	ComboComponent->ResetComboState();
}

void UGameplayAbility_ComboLight::OnMontageCancelled_Implementation()
{
	//蒙太奇动画被取消了，重置轻攻击段数
	Super::OnMontageCancelled_Implementation();
	ComboComponent->ResetComboState();
}

void UGameplayAbility_ComboLight::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	//蒙太奇其动画被打断，可能是开始下一次攻击，轻攻击段数不充值，交给其他能力来处理
}
