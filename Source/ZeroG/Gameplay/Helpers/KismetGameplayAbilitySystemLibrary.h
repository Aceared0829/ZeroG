// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"

#include "Kismet/BlueprintFunctionLibrary.h"

#include "KismetGameplayAbilitySystemLibrary.generated.h"

class UAbilitySystemComponent;
struct FGameplayAttributeData;
/**
 * 
 */
UCLASS(meta=(BlueprintThreadSafe,MinimalAPI))
class ZEROG_API UKismetGameplayAbilitySystemLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable,BlueprintGetter,Category="Kismet GAS Library",DisplayName="Get Gameplay Attribute")
	static FGameplayAttribute GetGameplayAttribute(const UAttributeSet* AttributeSet, FName AttributePropertyName);
	
	UFUNCTION(BlueprintCallable,BlueprintGetter,Category="Kismet GAS Library",DisplayName="Get Gameplay Attribute Data Value")
	static float GetGameplayAttributeDataValue(const FGameplayAttributeData& AttributeData);
	
	UFUNCTION(BlueprintCallable,BlueprintSetter,Category="Kismet GAS Library",DisplayName="Set Gameplay Attribute Data Value")
	static void SetGameplayAttributeDataValue(UAbilitySystemComponent* ASCRef, const UAttributeSet* AttributeSet, FName AttributePropertyName, float NewValue);
	
	UFUNCTION(BlueprintCallable,BlueprintSetter,Category="Kismet GAS Library",DisplayName="Init Gameplay Attribute Data Value")
	static void InitGameplayAttributeDataValue(FGameplayAttributeData& AttributeData, float NewValue);
	
	UFUNCTION(BlueprintCallable,BlueprintPure,Category="Kismet GAS Library",DisplayName="GameplayAbility是否给于")
	static bool ASCHasGivenAbility(UAbilitySystemComponent* ASCRef, TSubclassOf<UGameplayAbility> AbilityClass);
};
