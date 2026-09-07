// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_KongFuAttack.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"

#include "MotionWarpingComponent.h"

#include "Camera/CameraActor.h"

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
bool UGameplayAbility_KongFuAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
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

	// 检查各种状态标签
	const bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);  // 是否正在闪避
	const bool bIsHeavyAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackEndTag);  // 是否正在重击
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);  // 是否正在技能攻击
	const bool bIsKongFuAttackWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialKongFuAttackWindow);  // 是否在武学击窗口内
	const bool bIsKongFuRealCDActive = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackRealCDTag);  // 是否处于武学击真实CD

	// 真实CD期间，禁止再次激活武学击
	if (bIsKongFuRealCDActive)
	{
		return false;
	}
	
	// 闪避期间：只有在"武学击衔接窗口"内才允许释放武学击
	if (bIsDodging && !bIsKongFuAttackWindow)
	{
		return false;
	}

	// 攻击互斥：若已在特殊武学击/武学击/易武技状态中，则禁止再次进入（武学击自身窗口除外）
	if (bIsSkillAttacking && !bIsKongFuAttackWindow)
	{
		return false;
	}

	// 重击限制：重击过程中仅在允许切入武学击的窗口内可释放武学击
	if (bIsHeavyAttacking && !bIsKongFuAttackWindow)
	{
		return false;
	}
	
	return true;
}

// 选择要播放的蒙太奇动画
void UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation AvatarActor is null"));
		return;
	}

	//获取连击组件,如果没有连击组件则直接返回
	if (!AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp,Warning,TEXT("UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation AvatarActor does not implement IAttackSystemInterface"));
		return;
	}
	if (!ComboComponent.IsValid())
	{
		ComboComponent = IAttackSystemInterface::Execute_GetComboComponent(AvatarActor);
	}
	if (!ComboComponent.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation ComboComponent is null"));
		return;
	}
	ComboComponent = AvatarActor->FindComponentByClass<UComboComponent>();
	
	// 获取当前武学击的攻击段数
	int32 CurrentKongFuAttackCount = ComboComponent.Get()->KongFuAttackCount;
	//根据当前的武学击攻击段数选择不同的蒙太奇动画
	if (CurrentKongFuAttackCount<0||CurrentKongFuAttackCount>=ComboComponent->KongFuAttackMontagesCurrentToPlay.Num())
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation CurrentKongFuAttackCount is out of range: %d"), CurrentKongFuAttackCount);
		ComboComponent->ResetKongFuAttackCount();
		CurrentKongFuAttackCount = 0;
		return;
	}
	
	// 如果武学击不是连续的，重置攻击计数
	if (!ComboComponent->bIsKongFuAttackContinuous)
	{
		CurrentKongFuAttackCount = 0;
		ComboComponent->ResetKongFuAttackCount();
	}
	
	// 根据当前段数获取对应的蒙太奇数据
	if (ComboComponent->KongFuAttackMontagesCurrentToPlay.IsValidIndex(CurrentKongFuAttackCount))
	{
		GameplayMontage = ComboComponent->KongFuAttackMontagesCurrentToPlay[CurrentKongFuAttackCount];
		UE_LOG(LogZeroGCombo, Log, TEXT("[KongFu::Select] idx=%d/%d montage=%s"),
			CurrentKongFuAttackCount, ComboComponent->KongFuAttackMontagesCurrentToPlay.Num(),
			GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::SelectMontageToPlay_Implementation KongFuAttackMontagesCurrentToPlay is not valid for index: %d"), CurrentKongFuAttackCount);
	}
	
	// 处理角色旋转朝向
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

void UGameplayAbility_KongFuAttack::ApplyProcessCDGameplayEffectToOwner()
{
	//在挂载这个之前，要先把这个GE卸载一下，避免因为某些原因没有正常卸载导致的CD窗口错位问题
	GetAbilitySystemComponentFromActorInfo()->RemoveActiveGameplayEffectBySourceEffect
		(ProcessCDGameplayEffectClassRef, GetAbilitySystemComponentFromActorInfo(), -1);
	
	// 过程CD的设计目的：先进入一个"可继续衔接"的时间窗。
	// 在这个GE持续期间，技能不锁死正式CD，仍可再次触发（具体是否可放由标签/窗口判定）。
	// 规划中的正式CD锁定会在该GE结束时触发（这部分逻辑后续再补）。
	const int32 CurrentKongFuAttackCount = ComboComponent.Get()->KongFuAttackCount;
	const int32 KongFuAttackTotalCount = ComboComponent.Get()->KongFuAttackMontagesCurrentToPlay.Num();
	
	// 只给前置段挂过程CD：最后一段改为直接挂真实CD。
	if (CurrentKongFuAttackCount<KongFuAttackTotalCount-1)
	{
		UGameplayEffect* ProcessCDGameplayEffect = ProcessCDGameplayEffectClassRef ? ProcessCDGameplayEffectClassRef->GetDefaultObject<UGameplayEffect>() : nullptr;
		
		if (!ProcessCDGameplayEffect)
		{
			UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation ProcessCDGameplayEffectClassRef is null or invalid"));
			return;
		}
		ApplyGameplayEffectToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, ProcessCDGameplayEffect, GetAbilityLevel(CurrentSpecHandle, CurrentActorInfo));
	}
}

void UGameplayAbility_KongFuAttack::ForceCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	UGameplayEffect* CooldownGE = EndCDGameplayEffectClassRef ? EndCDGameplayEffectClassRef->GetDefaultObject<UGameplayEffect>() : nullptr;
	if (CooldownGE)
	{
		ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, CooldownGE, GetAbilityLevel(Handle, ActorInfo));
	}
}

// 蒙太奇动画开始时调用
void UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation AvatarActor is null"));
		return;
	}
	if (!ComboComponent.IsValid())
	{
		if (!AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
		{
			UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation AvatarActor does not implement IAttackSystemInterface"));
			return;
		}
		ComboComponent = IAttackSystemInterface::Execute_GetComboComponent(AvatarActor);
		if (!ComboComponent.IsValid())
		{
			// 连击组件无效，无法推进武学击段数
			UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation ComboComponent is invalid"));
			return;
		}
	}
	
	// 放在蒙太奇"开始播放后一瞬间"调用，是为了让过程CD与实际出招同步：
	// 只有动作真正起播才进入过程CD窗口，避免过早计时造成手感和判定错位。
	ApplyProcessCDGameplayEffectToOwner();
	
	// 增加武学击攻击计数
	UComboComponent* ComboComponentRef = ComboComponent.Get();
	ComboComponentRef->KongFuAttackCount++;
	const int32 KongFuAttackTotalCount = ComboComponentRef->KongFuAttackMontagesCurrentToPlay.Num();
	
	// 最后一段：立即进入真实CD；前置段：保持可衔接状态
	if (ComboComponentRef->KongFuAttackCount>=KongFuAttackTotalCount)
	{
		ComboComponentRef->bIsKongFuAttackContinuous = false;
		ForceCooldown(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo);
	}
	else
	{
		ComboComponentRef->bIsKongFuAttackContinuous = true;
	}
	
	//蒙太奇动画开始之后，储存当前动画蒙太奇播放速率，为卡刀手感做准备
	if (!AvatarActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		// 角色未实现攻击系统接口，无法访问武器与攻击数据
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation Avatar does not implement AttackSystemInterface"));
		return;
	}
	UWeaponComponent* WeaponComponent = IAttackSystemInterface::Execute_GetWeaponComponent(AvatarActor);
	if (!WeaponComponent)
	{
		// 武器组件无效，后续武学击数据无法正常同步
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_KongFuAttack::OnMontageStarted_Implementation WeaponComponent is invalid"));
		return;
	}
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
void UGameplayAbility_KongFuAttack::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	//武学击攻击段数交给CD来控制	
	if (ComboComponent.IsValid())
	{
		ComboComponent->ResetComboState();
	}
}

// 蒙太奇动画被取消时调用
void UGameplayAbility_KongFuAttack::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	//武学击攻击段数交给CD来控制
}

void UGameplayAbility_KongFuAttack::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();	
	//武学击攻击段数交给CD来控制
}

