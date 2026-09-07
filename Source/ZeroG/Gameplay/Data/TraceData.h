// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/ScriptDelegateFwd.h"

#include "TraceData.generated.h"

/**
 * 
 */

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTraceHitDelegate, const FHitResult&, HitResult);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnUpdateWeaponDelegate);

UENUM(BlueprintType)
enum class ETraceShapeType : uint8
{
	LineTrace UMETA(DisplayName = "LineTrace"),
	BoxTrace UMETA(DisplayName = "BoxTrace"),
	SphereTrace UMETA(DisplayName = "SphereTrace"),
	CapsuleTrace UMETA(DisplayName = "CapsuleTrace")
};

UENUM()
enum class ETraceNums : uint8
{
	Single,
	Multiply
};