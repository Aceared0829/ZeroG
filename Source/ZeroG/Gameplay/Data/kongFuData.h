// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "kongFuData.generated.h"

/**
 * 
 */

class UDataAsset_ComboOfMontage;

UENUM(BlueprintType)
enum class EWeaponType:uint8
{
	None UMETA(DisplayName = "None"),
	Sword UMETA(DisplayName = "剑"),
	Greatsword UMETA(DisplayName = "大剑"),
	DoubleSword UMETA(DisplayName = "双剑"), //当前不支持双剑，暂时不添加双持武器的功能
	Axe UMETA(DisplayName = "斧"),
	Bow UMETA(DisplayName = "弓"),
	Staff UMETA(DisplayName = "法杖"),
	Dagger UMETA(DisplayName = "匕首"),
};

/*
 * 我们要修改的也是这个。
 */
//用于存储连击动画蒙太奇的数据资源和对应的标签
USTRUCT(BlueprintType)
struct FComboMontagePair
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EWeaponType WeaponType = EWeaponType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag KongFuTypeTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UDataAsset_ComboOfMontage> MontageDataAsset;
};

USTRUCT(BlueprintType)
struct FKongFuData
{
	GENERATED_BODY()

	//这个结构体用于存储武学数据，包括武器类型和对应的标签,只能在编辑器中设置，运行时读取
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	EWeaponType WeaponType = EWeaponType::None;

	//这个可以随意改变，到时候可以设置一个武器所对应的武学技能是什么
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag KongFuTypeTag; 
};
