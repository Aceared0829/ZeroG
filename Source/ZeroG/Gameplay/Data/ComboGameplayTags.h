// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "UObject/Object.h"
#include "ComboGameplayTags.generated.h"


//优化我的GameplayTag，定义一些常用的Tag和TagContainer，方便后续使用，推迟GameplayTag的定义
USTRUCT(BlueprintType)
struct ZEROG_API FComboGameplayTag
{
	GENERATED_BODY()

	/** Call once after GameplayTags manager is ready (recommended: from game module StartupModule). */
	static void Initialize();

private:
	static bool bInitialized;

public:
	static FGameplayTag TAG_KongFuAttackProcessCDTag;
	static FGameplayTag TAG_KongFuAttackRealCDTag;
	
	static FGameplayTag TAG_LightAttackTag;
	static FGameplayTag TAG_SpecialAttackTag;
	static FGameplayTag TAG_HeavyAttackTag;
	static FGameplayTag TAG_HeavyAttackStartTag;
	static FGameplayTag TAG_HeavyAttackLoopTag;
	static FGameplayTag TAG_HeavyAttackEndTag;
	static FGameplayTag TAG_KongFuAttackTag;
	static FGameplayTag TAG_SpecialKongFuAttackTag;
	static FGameplayTag TAG_SwitchWeaponAttackTag;
	
	static FGameplayTagContainer TAGS_SkillAttackTags;
	static FGameplayTagContainer TAGS_ComboAttackTags;

	static FGameplayTag TAG_LightAttackWindow;
	static FGameplayTag TAG_SpecialAttackWindow;
	static FGameplayTag TAG_HeavyAttackWindow;
	static FGameplayTag TAG_KongFuAttackWindow;
	static FGameplayTag TAG_SpecialKongFuAttackWindow;
	static FGameplayTag TAG_SwitchWeaponAttackWindow;
	
	static FGameplayTag TAG_DodgeCommon;
	static FGameplayTag TAG_DodgePerfect;
	static FGameplayTagContainer TAGS_DodgeTags;
	
	static FGameplayTag TAG_DamageCheck;
	static FGameplayTag TAG_DodgeWindow;
	
	static FGameplayTag TAG_Unbeatable;

	/**
	 * PR3: 命中数据 TargetData channel tag。
	 * 客户端通过 CallServerSetReplicatedTargetData 上报命中，服务器通过 TargetDataRepsDelegates[TAG_TargetData_Hit] 接收。
	 */
	static FGameplayTag TAG_TargetData_Hit;
};
