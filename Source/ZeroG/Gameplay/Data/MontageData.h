// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimMontage.h"

#include "UObject/SoftObjectPtr.h"

#include "MontageData.generated.h"

class UAnimMontage;

USTRUCT(BlueprintType)
struct ZEROG_API FMontagePlayData
{
	GENERATED_BODY()

	FMontagePlayData() = default;

	FMontagePlayData(
		const FName InTaskInstanceName,
		UAnimMontage* InMontageToPlay,
		const float InRate = 1.f,
		const FName InStartSection = NAME_None,
		const bool InbStopWhenAbilityEnds = true,
		const float InAnimRootMotionTranslationScale = 1.f,
		const float InStartTimeSeconds = 0.f,
		const bool InbAllowInterruptAfterBlendOut = false)
		: TaskInstanceName(InTaskInstanceName)
		, MontageToPlay(InMontageToPlay)
		, Rate(InRate)
		, StartSection(InStartSection)
		, bStopWhenAbilityEnds(InbStopWhenAbilityEnds)
		, AnimRootMotionTranslationScale(InAnimRootMotionTranslationScale)
		, StartTimeSeconds(InStartTimeSeconds)
		, bAllowInterruptAfterBlendOut(InbAllowInterruptAfterBlendOut)
	{}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	FName TaskInstanceName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	UAnimMontage* MontageToPlay = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float Rate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	FName StartSection = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	bool bStopWhenAbilityEnds = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float AnimRootMotionTranslationScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float StartTimeSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	bool bAllowInterruptAfterBlendOut = false;
};

USTRUCT(BlueprintType)
struct FAttackStutterSettings
{
	GENERATED_BODY()

	FAttackStutterSettings() = default;

	FAttackStutterSettings(const float InMontagePlayRateInit, const float InMontageStutterPlayRate,
		const float InMontageStutterDuration)
		: MontagePlayRateInit(InMontagePlayRateInit)
		, MontageStutterPlayRate(InMontageStutterPlayRate)
		, MontageStutterDuration(InMontageStutterDuration)
	{}

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category="AttackStutter")
	float MontagePlayRateInit = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float MontageStutterPlayRate = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float MontageStutterDuration = 0.1f;
};


USTRUCT(BlueprintType)
struct ZEROG_API FMontagePlayDataOfSoftRef
{
	GENERATED_BODY()

	FMontagePlayDataOfSoftRef() = default;

	FMontagePlayDataOfSoftRef(
		const FName InTaskInstanceName,
		const TSoftObjectPtr<UAnimMontage> InMontageToPlay,
		const float InRate = 1.f,
		const FName InStartSection = NAME_None,
		const bool InbStopWhenAbilityEnds = true,
		const float InAnimRootMotionTranslationScale = 1.f,
		const float InStartTimeSeconds = 0.f,
		const bool InbAllowInterruptAfterBlendOut = false)
		: TaskInstanceName(InTaskInstanceName)
		, MontageToPlay(InMontageToPlay)
		, Rate(InRate)
		, StartSection(InStartSection)
		, bStopWhenAbilityEnds(InbStopWhenAbilityEnds)
		, AnimRootMotionTranslationScale(InAnimRootMotionTranslationScale)
		, StartTimeSeconds(InStartTimeSeconds)
		, bAllowInterruptAfterBlendOut(InbAllowInterruptAfterBlendOut)
	{}

	/** 从硬引用结构体转换构造 */
	FMontagePlayDataOfSoftRef(const FMontagePlayData& Other)
		: TaskInstanceName(Other.TaskInstanceName)
		, MontageToPlay(Other.MontageToPlay)
		, Rate(Other.Rate)
		, StartSection(Other.StartSection)
		, bStopWhenAbilityEnds(Other.bStopWhenAbilityEnds)
		, AnimRootMotionTranslationScale(Other.AnimRootMotionTranslationScale)
		, StartTimeSeconds(Other.StartTimeSeconds)
		, bAllowInterruptAfterBlendOut(Other.bAllowInterruptAfterBlendOut)
	{}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	FName TaskInstanceName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	TSoftObjectPtr<UAnimMontage> MontageToPlay = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float Rate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	FName StartSection = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	bool bStopWhenAbilityEnds = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float AnimRootMotionTranslationScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	float StartTimeSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage")
	bool bAllowInterruptAfterBlendOut = false;
};

static FORCEINLINE FMontagePlayData MontagePlayDataSoftRefToHardRef(const FMontagePlayDataOfSoftRef& SoftRefData)
{
	return FMontagePlayData(
		SoftRefData.TaskInstanceName,
		SoftRefData.MontageToPlay.IsValid() ? SoftRefData.MontageToPlay.Get() : nullptr,
		SoftRefData.Rate,
		SoftRefData.StartSection,
		SoftRefData.bStopWhenAbilityEnds,
		SoftRefData.AnimRootMotionTranslationScale,
		SoftRefData.StartTimeSeconds,
		SoftRefData.bAllowInterruptAfterBlendOut
	);
}
