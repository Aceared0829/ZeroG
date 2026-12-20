// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DataAsset_AttributeSet_PlayerState.generated.h"

/**
 * 
 */
UCLASS(Blueprintable)
class ZEROG_API UDataAsset_AttributeSet_PlayerState : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category="Attribute")
	float MaxHealth;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attribute")
	float Attack;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attribute")
	float Defense;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite, Category="Attribute")
	float DamageReductionPercent;
	
public:
	UFUNCTION()
	void SetDefaultValueToAttributeSet(class UAttributeSet_PlayerState* AttributeSet);
};

//记录玩家属性的基础数值,方便动态变更值，只有基础数值，在玩家真正获得属性的时候才会变更这个值
USTRUCT(BlueprintType)
struct FAttributeSet_PlayerStateBaseValueRecord
{
	[[nodiscard]] FAttributeSet_PlayerStateBaseValueRecord(const float MaxHealth, const float Power,
		const float Defense, const float DamageReductionPercent)
		: MaxHealth(MaxHealth),
		  Attack(Power),
		  Defense(Defense),
		  DamageReductionPercent(DamageReductionPercent)
	{
	}

	[[nodiscard]] FAttributeSet_PlayerStateBaseValueRecord() = default;
	
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="Attribute")
	float MaxHealth = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="Attribute")
	float Attack = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="Attribute")
	float Defense = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="Attribute")
	float DamageReductionPercent = 0.0f;
};
