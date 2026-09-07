// Fill out your copyright notice in the Description page of Project Settings.

#include "ComboGameplayTags.h"

#include "GameplayTagsManager.h"

bool FComboGameplayTag::bInitialized = false;

FGameplayTag FComboGameplayTag::TAG_KongFuAttackProcessCDTag;
FGameplayTag FComboGameplayTag::TAG_KongFuAttackRealCDTag;

FGameplayTag FComboGameplayTag::TAG_LightAttackTag;
FGameplayTag FComboGameplayTag::TAG_SpecialAttackTag;
FGameplayTag FComboGameplayTag::TAG_HeavyAttackTag;
FGameplayTag FComboGameplayTag::TAG_HeavyAttackStartTag;
FGameplayTag FComboGameplayTag::TAG_HeavyAttackLoopTag;
FGameplayTag FComboGameplayTag::TAG_HeavyAttackEndTag;
FGameplayTag FComboGameplayTag::TAG_KongFuAttackTag;
FGameplayTag FComboGameplayTag::TAG_SpecialKongFuAttackTag;
FGameplayTag FComboGameplayTag::TAG_SwitchWeaponAttackTag;

FGameplayTagContainer FComboGameplayTag::TAGS_SkillAttackTags;
FGameplayTagContainer FComboGameplayTag::TAGS_ComboAttackTags;

FGameplayTag FComboGameplayTag::TAG_LightAttackWindow;
FGameplayTag FComboGameplayTag::TAG_SpecialAttackWindow;
FGameplayTag FComboGameplayTag::TAG_HeavyAttackWindow;
FGameplayTag FComboGameplayTag::TAG_KongFuAttackWindow;
FGameplayTag FComboGameplayTag::TAG_SpecialKongFuAttackWindow;
FGameplayTag FComboGameplayTag::TAG_SwitchWeaponAttackWindow;

FGameplayTag FComboGameplayTag::TAG_DamageCheck;
FGameplayTag FComboGameplayTag::TAG_DodgeWindow;
FGameplayTag FComboGameplayTag::TAG_DodgeCommon;
FGameplayTag FComboGameplayTag::TAG_DodgePerfect;
FGameplayTagContainer FComboGameplayTag::TAGS_DodgeTags;

FGameplayTag FComboGameplayTag::TAG_Unbeatable;

FGameplayTag FComboGameplayTag::TAG_TargetData_Hit;

void FComboGameplayTag::Initialize()
{
	if (bInitialized)
	{
		return;
	}

	// Ensure GameplayTags manager is created/loaded.
	UGameplayTagsManager::Get();
	
	TAG_KongFuAttackProcessCDTag = FGameplayTag::RequestGameplayTag(FName("CD.Combo.Attack.KongFu.Process"));
	TAG_KongFuAttackRealCDTag = FGameplayTag::RequestGameplayTag(FName("CD.Combo.Attack.KongFu.Real"));
	

	TAG_LightAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Light"));
	TAG_SpecialAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Special"));
	TAG_HeavyAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Heavy"));
	TAG_HeavyAttackStartTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Heavy.Start"));
	TAG_HeavyAttackLoopTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Heavy.Loop"));
	TAG_HeavyAttackEndTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.Heavy.End"));
	TAG_KongFuAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.KongFuAttack"));
	TAG_SpecialKongFuAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.SpecialKongFuAttack"));
	TAG_SwitchWeaponAttackTag = FGameplayTag::RequestGameplayTag(FName("Combo.Attack.SwitchWeaponAttack"));
	
	TAGS_SkillAttackTags.Reset();
	TAGS_SkillAttackTags.AddTag(TAG_KongFuAttackTag);
	TAGS_SkillAttackTags.AddTag(TAG_SpecialKongFuAttackTag);
	TAGS_SkillAttackTags.AddTag(TAG_SwitchWeaponAttackTag);

	TAGS_ComboAttackTags.Reset();
	TAGS_ComboAttackTags.AddTag(TAG_LightAttackTag);
	TAGS_ComboAttackTags.AddTag(TAG_SpecialAttackTag);
	TAGS_ComboAttackTags.AddTag(TAG_HeavyAttackTag);

	TAG_LightAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.LightWindow"));
	TAG_SpecialAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.SpecialWindow"));
	TAG_HeavyAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.HeavyWindow"));
	TAG_KongFuAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.KongFuAttackWindow"));
	TAG_SpecialKongFuAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.SpecialKongFuAttackWindow"));
	TAG_SwitchWeaponAttackWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.SwitchWeaponWindow"));

	TAG_DamageCheck = FGameplayTag::RequestGameplayTag(FName("Combo.State.DamageCheck"));
	TAG_DodgeWindow = FGameplayTag::RequestGameplayTag(FName("Combo.State.DodgeWindow"));
	
	TAG_DodgeCommon = FGameplayTag::RequestGameplayTag(FName("Combo.Dodge.Common"));
	TAG_DodgePerfect = FGameplayTag::RequestGameplayTag(FName("Combo.Dodge.Perfect"));
	
	TAGS_DodgeTags.Reset();
	TAGS_DodgeTags.AddTag(TAG_DodgeCommon);
	TAGS_DodgeTags.AddTag(TAG_DodgePerfect);
	
	TAG_Unbeatable = FGameplayTag::RequestGameplayTag(FName("Combo.State.Unbeatable"));

	TAG_TargetData_Hit = FGameplayTag::RequestGameplayTag(FName("Combo.TargetData.Hit"));

	bInitialized = true;
}
