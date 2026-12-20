#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Kismet/KismetSystemLibrary.h"

#include "MotionMatchingInCpp/CommonGameplay/Player/Data/TraversalStructs.h"

#include "TraversalComponent.generated.h"

class UChooserTable;
class UPlayMontageHelpers;

DECLARE_LOG_CATEGORY_EXTERN(LogTraversalComponent, Log, All);

enum class ETraversalAttempt : uint8
{
	Ready, Started, Busy, Blocked, InvalidOwner, NoObstacle, InvalidLedge,
	NoClearance, NoMontage, Banned, PlaybackFailed
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MOTIONMATCHINGINCPP_API UTraversalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTraversalComponent();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

public:
	/** Player forward speed, never lateral speed, extends the ground sweep. */
	FTraversalCheckInputs BuildTraversalCheckInputs() const;

	UPROPERTY(EditDefaultsOnly, Category="Traversal|Probe", meta=(ClampMin="1"))
	double StandingReach = 75.0;

	UPROPERTY(EditDefaultsOnly, Category="Traversal|Probe", meta=(ClampMin="1"))
	double RunningReach = 350.0;

	UPROPERTY(EditDefaultsOnly, Category="Traversal|Probe")
	double AirEndHeight = 50.0;

	UFUNCTION(BlueprintCallable, Category="默认")
	void PerformTraversalAction();
	
	UFUNCTION(BlueprintCallable, Category="默认")
	void TryTraversalAction(FTraversalCheckInputs Inputs, TEnumAsByte<EDrawDebugTrace::Type> DebugType,
	                        bool& TraversalCheckFailed, bool& MontageSelectionFailed);

	UFUNCTION(BlueprintCallable, Category="默认")
	void SetWarpTargets();

	UFUNCTION(BlueprintCallable)
	void SetMovementMode(TEnumAsByte<EMovementMode> NewMovementMode);
	
	UFUNCTION(BlueprintCallable)
	void SetReplicationBehavior(bool ClientAuthoritative);

	UFUNCTION(BlueprintCallable, Category="默认")
	bool TagCompare(const TArray<FName>& TheComponentTags, ETraversalActionType CheckForThis);

	UFUNCTION(BlueprintCallable,BlueprintPure, Category="默认")
	FTraversalCheckResult GetTraversalResult() const;

public:
	UPROPERTY(BlueprintReadWrite, Category="默认")
	FCharacterPropertiesForTraversal CharacterProperties;

	UPROPERTY(BlueprintReadOnly, Category="默认")
	FTraversalCheckResult TraversalResult;

public:
	UPROPERTY(BlueprintReadOnly, Transient, Category="Traversal")
	bool bIsDoingTraversalAction;

	/** Probe and evaluate the chooser without publishing, moving or playing a montage. */
	ETraversalAttempt EvaluateTraversal(const FTraversalCheckInputs& Inputs, FTraversalCheckResult& OutResult,
		EDrawDebugTrace::Type DebugType = EDrawDebugTrace::None);

	ETraversalAttempt TryStartTraversal(const FTraversalCheckInputs& Inputs, EDrawDebugTrace::Type DebugType = EDrawDebugTrace::None);
	void CancelTraversal();

	// Local presentation on the predicting pawn, authority and simulated proxies.
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnTraversalStateChanged, bool);
	FOnTraversalStateChanged OnTraversalStateChanged;

private:
	UFUNCTION(Server, Reliable)
	void ServerRequestTraversal(uint32 RequestId, ETraversalActionType PredictedAction, FVector_NetQuantize FrontLedge);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastTraversal(uint32 RequestId, const FTraversalCheckResult& Result);

	UFUNCTION(Client, Reliable)
	void ClientRejectTraversal(uint32 RequestId);

	uint32 PendingPrediction = 0;
	bool BeginTraversal(const FTraversalCheckResult& Candidate);
	void FinishTraversal(uint32 Id, bool bCompleted);
	uint32 ActionId = 0;
	bool bAddedIgnore = false;
	bool bFinishing = false;
	TEnumAsByte<EMovementMode> PreviousMode = MOVE_None;
	uint8 PreviousCustomMode = 0;
	TWeakObjectPtr<class UAbilitySystemComponent> ActiveAbilitySystem;

	ETraversalAttempt DetectObstacle(const FTraversalCheckInputs& Inputs, EDrawDebugTrace::Type DebugType,
		FTraversalCheckResult& Result, TArray<FName>& Tags);
	bool CheckClearance(const FHitResult& Hit, EDrawDebugTrace::Type DebugType, FTraversalCheckResult& Result);
	bool SelectMontage(FTraversalCheckResult& Result);
	bool RefreshCharacterProperties();

	UPROPERTY(EditAnywhere, Category="默认")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UPlayMontageHelpers> ActiveMontageHelper;

public:
	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category="默认")
	TMap<FString, ETraversalActionType> BannedTags;

public:
	//跑酷计算常量。
	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	double MinLedgeWidth;

	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	bool bPersistentShowTrace;

	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	bool bShowTrace;

	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	bool bTraceComplex;

	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	double MinFrontLedgeDepth;

	/** 跑酷蒙太奇选择器表（CHT_TraversalMontages） */
	UPROPERTY(BlueprintReadWrite, EditDefaultsOnly, Category = "默认")
	TObjectPtr<UChooserTable> TraversalMontagesChooser;
};
