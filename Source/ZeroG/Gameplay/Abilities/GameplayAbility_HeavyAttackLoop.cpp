// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_HeavyAttackLoop.h"

#include "AbilitySystemComponent.h"

#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

bool UGameplayAbility_HeavyAttackLoop::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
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
	
	bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);
	bool bIsLightAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackTag);
	bool bIsSpecialAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackTag);
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	//如果现在是吧，正在进行轻攻击或者切手击，不管是轻攻击还是重攻击，只有没有进行任何攻击的时候，才可以进行重攻击蓄力
	if (bIsLightAttacking||bIsSpecialAttacking||bIsSkillAttacking||bIsDodging)
	{
		return false;
	}
	
	//接下来检查当前处于重攻击的哪个阶段
	bool bInHeavyStart = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackStartTag);
	bool bInHeavyLoop = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackLoopTag);
	bool bInHeavyEnd = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackEndTag);
	
	//如果是处于重攻击的结束阶段的话，那么无法进入重攻击蓄力状态
	if (bInHeavyEnd)
	{
		return false;
	}
	bool bIsInHeavyWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackWindow);
	//如果是在轻攻击或者者重攻击的蓄力阶段的话，那么我们来检测一下是否在那个窗口期内
	if (bInHeavyStart&&bIsInHeavyWindow)
	{
		return true;
	}
	
	if (bInHeavyLoop&&bIsInHeavyWindow)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HeavyAttackLoop::CanActivateAbility In Heavy Attack Loop Window"));
		return true;
	}

	//如果不在任何阶段的话，那么无法进入重攻击蓄力状态
	return false;
}

void UGameplayAbility_HeavyAttackLoop::SelectMontageToPlay_Implementation()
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
	GameplayMontage = ComboComponent->HeavyAttackChargeMontageCurrentToPlay;
	UE_LOG(LogZeroGCombo, Log, TEXT("[HeavyLoop::Select] montage=%s"), GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	
}

void UGameplayAbility_HeavyAttackLoop::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	
	//重攻击蓄力开始后，不做任何处理
	UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_HeavyAttackLoop::OnMontageStarted_Implementation Heavy Attack Loop Started"));
	
	if (GameplayMontage && GetAvatarActorFromActorInfo()->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(GetAvatarActorFromActorInfo(), GameplayMontage->MontagePlayData.Rate);
	}
}

void UGameplayAbility_HeavyAttackLoop::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGameplayAbility_HeavyAttackLoop::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGameplayAbility_HeavyAttackLoop::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
