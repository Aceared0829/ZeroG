// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "MotionMatchingInCpp/CommonGameplay/Player/AnimPlayerController.h"

#include "ZeroGController.generated.h"

class UAbilitySystemComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API AZeroGController : public AAnimPlayerController
{
	GENERATED_BODY()
	
protected:
	virtual void OnRep_PlayerState() override;
	
public:
	UAbilitySystemComponent* GetAbilitySystemComponent() const;
};
