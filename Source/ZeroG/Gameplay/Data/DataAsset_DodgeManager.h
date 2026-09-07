// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimMontage.h"

#include "Engine/DataAsset.h"
#include "DataAsset_DodgeManager.generated.h"


class UAnimMontage;

UENUM(BlueprintType)
enum class EDodgeDirection : uint8
{
	FF UMETA(DisplayName = "前"),
	BB UMETA(DisplayName = "后"),
	LL UMETA(DisplayName = "左"),
	RR UMETA(DisplayName = "右"),
	FL UMETA(DisplayName = "前左"),
	FR UMETA(DisplayName = "前右"),
	BL UMETA(DisplayName = "后左"),
	BR UMETA(DisplayName = "后右"),
};

UENUM(BlueprintType)
enum class EDodgeType : uint8
{
	Common UMETA(DisplayName = "普通"),
	Perfect UMETA(DisplayName = "完美"),
};

USTRUCT(BlueprintType)
struct FMontageArray
{
	GENERATED_BODY()
	[[nodiscard]] FMontageArray() = default;
	[[nodiscard]] FMontageArray(const TArray<TSoftObjectPtr<UAnimMontage>>& InMontageArray) : MontageArray(InMontageArray) {}
	
	auto operator= (const FMontageArray& Other)
	{
		if (this != &Other)
		{
			MontageArray = Other.MontageArray;
		}
		return *this;
	}
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<TSoftObjectPtr<UAnimMontage>> MontageArray;
	
	void AddMontage(UAnimMontage* InMontage)
	{
		if (InMontage&& !MontageArray.Contains(InMontage))
		{
			MontageArray.Add(InMontage);
		}
	}
	
	UAnimMontage* GetRandomMontage() const
	{
		if (!MontageArray.IsEmpty())
		{
			const int32 RandomIndex = FMath::RandRange(0, MontageArray.Num() - 1);
			return MontageArray[RandomIndex].Get();
		}
		else
		{
			return nullptr;
		}
	}
};

USTRUCT(BlueprintType)
struct FDodgeMontageInfoBase
{
	GENERATED_BODY()
	[[nodiscard]] FDodgeMontageInfoBase() = default;
	[[nodiscard]] FDodgeMontageInfoBase(const TMap<EDodgeDirection, FMontageArray>& InDirectionMontageMap) : DirectionMontageMap(InDirectionMontageMap) {}
	auto operator= (const FDodgeMontageInfoBase& Other)
	{
		if (this != &Other)
		{
			DirectionMontageMap = Other.DirectionMontageMap;
		}
		return *this;
	}
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<EDodgeDirection, FMontageArray> DirectionMontageMap;
	
	void AddMontageArray(EDodgeDirection InDirection, const FMontageArray& InMontageArray)
	{
		if (!DirectionMontageMap.Contains(InDirection))
		{
			DirectionMontageMap.Add(InDirection, InMontageArray);
		}
		else
		{
			for (TSoftObjectPtr<UAnimMontage> Montage : InMontageArray.MontageArray)
			{
				DirectionMontageMap[InDirection].AddMontage(Montage.Get());
			}
		}
	}
	
	UAnimMontage* GetRandomMontageByDirection(const EDodgeDirection InDirection) const
	{
		if (const FMontageArray* MontageArrayPtr = DirectionMontageMap.Find(InDirection))
		{
			return MontageArrayPtr->GetRandomMontage();
		}
		else
		{
			return nullptr;
		}
	}
};

USTRUCT(BlueprintType)
struct FDodgeMontageInfo
{
	GENERATED_BODY()
	[[nodiscard]] FDodgeMontageInfo() = default;
	[[nodiscard]] explicit FDodgeMontageInfo(const TMap<EDodgeType, FDodgeMontageInfoBase>& InMontageInfoMap) : MontageInfoMap(InMontageInfoMap) {}
	auto operator= (const FDodgeMontageInfo& Other)
	{
		if (this != &Other)
		{
			MontageInfoMap = Other.MontageInfoMap;
		}
		return *this;
	}
	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<EDodgeType, FDodgeMontageInfoBase> MontageInfoMap;
	
	void AddMontageInfo(const EDodgeType InDodgeType, const FDodgeMontageInfoBase& InMontageInfoBase)
	{
		if (!MontageInfoMap.Contains(InDodgeType))
		{
			MontageInfoMap.Add(InDodgeType, InMontageInfoBase);
		}
		else
		{
			for (const auto& [Direction,MontageArray] : InMontageInfoBase.DirectionMontageMap)
			{
				MontageInfoMap[InDodgeType].AddMontageArray(Direction, MontageArray);
			}
		}
	}
	
	UAnimMontage* GetRandomMontageByDodgeTypeAndDirection(EDodgeType InDodgeType, EDodgeDirection InDirection) const
	{
		if (const FDodgeMontageInfoBase* MontageInfoBasePtr = MontageInfoMap.Find(InDodgeType))
		{
			return MontageInfoBasePtr->GetRandomMontageByDirection(InDirection);
		}
		else
		{
			return nullptr;
		}
	}
};

UCLASS()
class ZEROG_API UDataAsset_DodgeManager : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (AllowPrivateAccess = true))
	FDodgeMontageInfo DodgeMontageInfo;
};
