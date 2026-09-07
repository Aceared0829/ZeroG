// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "PlayMontageHelpers.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class USkeletalMeshComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMontagePlayDelegate, UAnimMontage*);

UENUM(BlueprintType)
enum class EPlayMontageHelperState : uint8
{
	Created UMETA(DisplayName = "Created"),
	Starting UMETA(DisplayName = "Starting"),
	Playing UMETA(DisplayName = "Playing"),
	BlendingOut UMETA(DisplayName = "BlendingOut"),
	Interrupted UMETA(DisplayName = "Interrupted"),
	Cancelling UMETA(DisplayName = "Cancelling"),
	Completed UMETA(DisplayName = "Completed"),
	Failed UMETA(DisplayName = "Failed"),
	Destroyed UMETA(DisplayName = "Destroyed")
};

/**
 * Lightweight C++ montage helper modeled after UAbilityTask_PlayMontageAndWait,
 * but without a GameplayAbilities dependency.
 *
 * Usage:
 *   UPlayMontageHelpers* Helper = UPlayMontageHelpers::Create(GetMesh(), AttackMontage);
 *   if (Helper)
 *   {
 *       Helper->OnMontageCompleted.AddLambda([](UAnimMontage* Montage) {});
 *       Helper->Play();
 *   }
 */
UCLASS()
class MOTIONMATCHINGINCPP_API UPlayMontageHelpers : public UObject
{
	GENERATED_BODY()

public:
	FOnMontagePlayDelegate OnMontageStarted;
	FOnMontagePlayDelegate OnMontageBlendIn;
	FOnMontagePlayDelegate OnMontageBlendOut;
	FOnMontagePlayDelegate OnMontageInterrupted;
	FOnMontagePlayDelegate OnMontageCompleted;
	FOnMontagePlayDelegate OnMontageCancelled;
	FOnMontagePlayDelegate OnMontageFailed;

	static UPlayMontageHelpers* Create(USkeletalMeshComponent* InSkeletalMeshComponent, UAnimMontage* InMontageToPlay);

	void Play(
		float Rate = 1.0f,
		FName StartSection = NAME_None,
		float AnimRootMotionTranslationScale = 1.0f,
		float StartTimeSeconds = 0.0f,
		bool bStopOtherMontages = true);

	void CancelMontage();

	bool IsPlaying() const;
	bool IsActive() const;
	bool IsTerminal() const;
	EPlayMontageHelperState GetState() const;

protected:
	virtual void BeginDestroy() override;

private:
	enum class EPlayMontageHelperTerminalEvent : uint8
	{
		Completed,
		Interrupted,
		Cancelled,
		Failed
	};

	UFUNCTION()
	void OnMontageStartedCallback(UAnimMontage* Montage);

	void OnMontageBlendedInCallback(UAnimMontage* Montage);
	void OnMontageBlendingOutCallback(UAnimMontage* Montage, bool bInterrupted);
	void OnMontageEndedCallback(UAnimMontage* Montage, bool bInterrupted);

	void BindDelegates();
	void UnbindDelegates();
	void DestroyHelper();
	void RestoreRootMotionTranslationScale();
	bool CanTransitionTo(EPlayMontageHelperState NewState) const;
	void TransitionTo(EPlayMontageHelperState NewState, const TCHAR* Reason);
	void BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent Event, UAnimMontage* Montage);
	static const TCHAR* StateToString(EPlayMontageHelperState InState);
	static const TCHAR* TerminalEventToString(EPlayMontageHelperTerminalEvent Event);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> CachedMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimInstance> CachedAnimInstance = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> CachedMontage = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> CachedCharacter = nullptr;

	EPlayMontageHelperState State = EPlayMontageHelperState::Created;

	bool bHasBroadcastTerminalEvent = false;
	bool bRootMotionTranslationScaleChanged = false;

	float OriginalRootMotionTranslationScale = 1.0f;
};
