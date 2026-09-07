// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "AttackSystemInterface.generated.h"

class UAttackBoxComponent;
class UHitDetectionComponent;
class UComboComponent;
class UMotionWarpingComponent;
class UWeaponComponent;
class USkeletalMeshComponent;

// This class does not need to be modified.
UINTERFACE()
class UAttackSystemInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class ZEROG_API IAttackSystemInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UComboComponent* GetComboComponent();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UMotionWarpingComponent* GetMotionWarpingComponent();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UWeaponComponent* GetWeaponComponent();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UAttackBoxComponent* GetAttackBoxComponent();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UHitDetectionComponent* GetHitDetectionComponent() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	USkeletalMeshComponent* InitializeMeshReference();
	
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	void StoreMontagePlayRate(const float& InRate);
};
