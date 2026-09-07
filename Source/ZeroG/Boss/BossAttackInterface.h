// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "Components/BossAttackComponent.h"

#include "UObject/Interface.h"
#include "BossAttackInterface.generated.h"

// This class does not need to be modified.
UINTERFACE()
class UBossAttackInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class ZEROG_API IBossAttackInterface
{
	GENERATED_BODY()

	// Add interface functions to this class. This is the class that will be inherited to implement this interface.
public:
	UFUNCTION(BlueprintCallable,BlueprintNativeEvent,DisplayName="获取Boss攻击组件",Category="Boss攻击接口")
	UBossAttackComponent* GetBossAttackComponent() const;
};
