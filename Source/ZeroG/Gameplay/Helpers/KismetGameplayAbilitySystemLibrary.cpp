// Fill out your copyright notice in the Description page of Project Settings.


#include "KismetGameplayAbilitySystemLibrary.h"

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "Audio/AudioTraceUtil.h"
#include "UObject/UnrealType.h"

FGameplayAttribute UKismetGameplayAbilitySystemLibrary::GetGameplayAttribute(
	const UAttributeSet* AttributeSet,
	const FName AttributePropertyName)
{
	
	if (!AttributeSet || AttributePropertyName.IsNone())
	{
		return FGameplayAttribute();
	}

	UClass* SetClass = AttributeSet->GetClass();
	if (!SetClass)
	{
		return FGameplayAttribute();
	}

	// 按“原版”思路：拿到 FProperty*
	FProperty* Prop = FindFProperty<FProperty>(SetClass, AttributePropertyName);
	if (!Prop)
	{
		return FGameplayAttribute();
	}

	// 只允许 AttributeSet 里的 GameplayAttributeData
	const FStructProperty* StructProp = CastField<FStructProperty>(Prop);
	if (!StructProp || StructProp->Struct != FGameplayAttributeData::StaticStruct())
	{
		return FGameplayAttribute();
	}

	FGameplayAttribute Attr;
	Attr.SetUProperty(Prop);
	return Attr;
}

float UKismetGameplayAbilitySystemLibrary::GetGameplayAttributeDataValue(
	const FGameplayAttributeData& AttributeData)
{
	return AttributeData.GetCurrentValue();
}

void UKismetGameplayAbilitySystemLibrary::SetGameplayAttributeDataValue(
	UAbilitySystemComponent* ASCRef,
	const UAttributeSet* AttributeSet,
	const FName AttributePropertyName,
	float NewValue)
{
	if (!ensure(ASCRef))
	{
		return;
	}

	const FGameplayAttribute Attr = GetGameplayAttribute(AttributeSet, AttributePropertyName);
	if (!Attr.IsValid())
	{
		return;
	}

	ASCRef->SetNumericAttributeBase(Attr, NewValue);
}

void UKismetGameplayAbilitySystemLibrary::InitGameplayAttributeDataValue(FGameplayAttributeData& AttributeData,
	float NewValue)
{
	AttributeData.SetBaseValue(NewValue);
	AttributeData.SetCurrentValue(NewValue);
}

bool UKismetGameplayAbilitySystemLibrary::ASCHasGivenAbility(UAbilitySystemComponent* ASCRef,
	TSubclassOf<UGameplayAbility> AbilityClass)
{
	if (!ASCRef || !*AbilityClass)
	{
		return false;
	}

	TArray<FGameplayAbilitySpec*> MatchingSpecs;
	ASCRef->GetActivatableGameplayAbilitySpecsByAllMatchingTags(FGameplayTagContainer(), MatchingSpecs, true);

	for (const FGameplayAbilitySpec* Spec : MatchingSpecs)
	{
		if (Spec->Ability && Spec->Ability->GetClass() == *AbilityClass)
		{
			return true;
		}
	}

	return false;
}
