// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "AttributeSet_PlayerState.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChangedDeleagated,const float&, CurrentHealth,const float&, MaxHealth);

UCLASS()
class ZEROG_API UAttributeSet_PlayerState : public UAttributeSet
{
	GENERATED_BODY()
public:
	UAttributeSet_PlayerState();
	
protected:
	
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
public:
	UPROPERTY(BlueprintAssignable)
	FOnHealthChangedDeleagated OnHealthChanged;
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere,ReplicatedUsing=OnRep_MaxHealth, Category = "Attributes")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UAttributeSet_PlayerState, MaxHealth)
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere,ReplicatedUsing=OnRep_CurrentHealth, Category = "Attributes")
	FGameplayAttributeData CurrentHealth;
	ATTRIBUTE_ACCESSORS(UAttributeSet_PlayerState, CurrentHealth)
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere,Replicated, Category = "Attributes")
	FGameplayAttributeData Attack;
	ATTRIBUTE_ACCESSORS(UAttributeSet_PlayerState, Attack)
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere,Replicated, Category = "Attributes")
	FGameplayAttributeData Defense;
	ATTRIBUTE_ACCESSORS(UAttributeSet_PlayerState, Defense)
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere,Replicated, Category = "Attributes")
	FGameplayAttributeData DamageReductionPercent;
	ATTRIBUTE_ACCESSORS(UAttributeSet_PlayerState, DamageReductionPercent)
	
	UFUNCTION()
	void OnRep_MaxHealth();
	
	UFUNCTION() 
	void OnRep_CurrentHealth();
};
