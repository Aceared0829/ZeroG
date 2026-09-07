// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"

#include "GameFramework/PlayerState.h"
#include "ZeroGPlayerState.generated.h"

class UAttributeSet_AttackProperty;
class UAttributeSet_PlayerState;
class UAbilitySystemComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API AZeroGPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
public:
	AZeroGPlayerState();
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
public:
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,Category="组件|abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="组件|abilities")
	TObjectPtr<UAttributeSet_PlayerState> AttributeSet_PlayerState;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="组件|abilities")
	TObjectPtr<UAttributeSet_AttackProperty> AttributeSet_AttackProperty;
	
public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
};
