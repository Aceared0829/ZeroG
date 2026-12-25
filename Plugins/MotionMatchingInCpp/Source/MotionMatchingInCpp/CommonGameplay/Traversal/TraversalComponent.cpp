// Copyright ZhaoZining. All Rights Reserved.

/** 实现跑酷障碍检测、Chooser 动作选择、蒙太奇播放和状态清理。 */

#include "TraversalComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimationWarpingLibrary.h"
#include "Components/SkeletalMeshComponent.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MotionWarpingComponent.h"
#include "UObject/ConstructorHelpers.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/PlayMontageHelpers.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/Interfaces/Interface_PlayerCharacter.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/Interfaces/Interface_MotionMatching.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalCalculationsFunctionLibrary.h"

#include "Chooser.h"
#include "ChooserPropertyAccess.h"
#include "IObjectChooser.h"
#include "StructUtils/InstancedStruct.h"

DEFINE_LOG_CATEGORY(LogTraversalComponent);

namespace
{
// Pose matching can return the first sample of a long approach. Starting that far
// back when already near the rail makes FrontLedge pull the capsule backwards.
// Only trim the approach, never advance beyond the start of hand contact.
float MatchApproach(const UAnimMontage* Montage, float SelectedTime, double Distance, double Radius, bool bAirborne)
{
	TArray<FMotionWarpingWindowData> Windows;
	UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(
		Montage, TEXT("FrontLedge"), Windows);
	if (Windows.IsEmpty() || SelectedTime >= Windows[0].StartTime) return SelectedTime;

	// A held jump has already covered the take-off and approach. Catch montages
	// include that motion before FrontLedge; replaying it with collision ignored
	// overshoots the rail and forces the warp to pull the character back.
	if (bAirborne) return Windows[0].StartTime;

	float Low = SelectedTime;
	float High = Windows[0].StartTime;
	float Authored = 0.f;
	const FName Curve(TEXT("Distance_From_Ledge"));
	const bool HasDistance = UAnimationWarpingLibrary::GetCurveValueFromAnimation(Montage, Curve, Low, Authored)
		&& Authored < 0.f;
	const auto Remaining = [&](float Time)
	{
		float Value = 0.f;
		if (HasDistance && UAnimationWarpingLibrary::GetCurveValueFromAnimation(Montage, Curve, Time, Value))
			return -double(Value);

		// Mantles may have no distance curve. Leave room to plant both hands.
		const auto Root = Montage->ExtractRootMotionFromTrackRange(Time, Windows[0].StartTime,
			FAnimExtractContext(double(Time), true));
		return Root.GetTranslation().Size2D() + 2.0 * Radius;
	};
	if (Remaining(Low) <= Distance) return Low;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		const float Mid = (Low + High) * .5f;
		if (Remaining(Mid) > Distance) Low = Mid;
		else High = Mid;
	}
	return High;
}

FString TraversalActionToString(const ETraversalActionType ActionType)
{
	return UEnum::GetValueAsString(ActionType);
}

FString MovementModeToString(const EMovementMode MovementMode)
{
	switch (MovementMode)
	{
	case MOVE_None:
		return TEXT("MOVE_None");
	case MOVE_Walking:
		return TEXT("MOVE_Walking");
	case MOVE_NavWalking:
		return TEXT("MOVE_NavWalking");
	case MOVE_Falling:
		return TEXT("MOVE_Falling");
	case MOVE_Swimming:
		return TEXT("MOVE_Swimming");
	case MOVE_Flying:
		return TEXT("MOVE_Flying");
	case MOVE_Custom:
		return TEXT("MOVE_Custom");
	default:
		return FString::Printf(TEXT("Unknown(%d)"), static_cast<int32>(MovementMode));
	}
}

FString GetStructPropertyName(const UScriptStruct* Struct, const FProperty* Property)
{
	if (!Property)
	{
		return FString();
	}

	if (Struct)
	{
		const FString AuthoredName = Struct->GetAuthoredNameForField(Property);
		if (!AuthoredName.IsEmpty())
		{
			return AuthoredName;
		}
	}

	return Property->GetName();
}

FProperty* FindStructPropertyByName(const UScriptStruct* Struct, const TCHAR* PropertyName)
{
	if (!Struct || !PropertyName)
	{
		return nullptr;
	}

	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		FProperty* Property = *It;
		const FString AuthoredName = GetStructPropertyName(Struct, Property);
		if (AuthoredName.Equals(PropertyName, ESearchCase::IgnoreCase) ||
			Property->GetName().Equals(PropertyName, ESearchCase::IgnoreCase) ||
			Property->GetName().StartsWith(FString::Printf(TEXT("%s_"), PropertyName), ESearchCase::IgnoreCase))
		{
			return Property;
		}
	}

	return nullptr;
}

bool HasStructProperty(const UScriptStruct* Struct, const TCHAR* PropertyName)
{
	return FindStructPropertyByName(Struct, PropertyName) != nullptr;
}

void SetBoolStructProperty(const UScriptStruct* Struct, void* StructMemory, const TCHAR* PropertyName, const bool Value)
{
	if (FBoolProperty* Property = CastField<FBoolProperty>(FindStructPropertyByName(Struct, PropertyName)))
	{
		Property->SetPropertyValue_InContainer(StructMemory, Value);
	}
}

void SetNumericStructProperty(const UScriptStruct* Struct, void* StructMemory, const TCHAR* PropertyName, const double Value)
{
	if (FNumericProperty* Property = CastField<FNumericProperty>(FindStructPropertyByName(Struct, PropertyName)))
	{
		void* ValuePtr = Property->ContainerPtrToValuePtr<void>(StructMemory);
		if (Property->IsFloatingPoint())
		{
			Property->SetFloatingPointPropertyValue(ValuePtr, Value);
		}
		else
		{
			Property->SetIntPropertyValue(ValuePtr, static_cast<int64>(Value));
		}
	}
}

void SetIntegralStructProperty(const UScriptStruct* Struct, void* StructMemory, const TCHAR* PropertyName, const int64 Value)
{
	FProperty* Property = FindStructPropertyByName(Struct, PropertyName);
	if (FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		EnumProperty->GetUnderlyingProperty()->SetIntPropertyValue(
			EnumProperty->ContainerPtrToValuePtr<void>(StructMemory),
			Value);
		return;
	}

	if (FNumericProperty* NumericProperty = CastField<FNumericProperty>(Property))
	{
		NumericProperty->SetIntPropertyValue(NumericProperty->ContainerPtrToValuePtr<void>(StructMemory), Value);
	}
}

void SetStructPropertyValue(const UScriptStruct* Struct, void* StructMemory, const TCHAR* PropertyName,
                            const UScriptStruct* SourceStruct, const void* SourceMemory)
{
	if (FStructProperty* Property = CastField<FStructProperty>(FindStructPropertyByName(Struct, PropertyName)))
	{
		if (Property->Struct == SourceStruct && SourceMemory)
		{
			Property->Struct->CopyScriptStruct(Property->ContainerPtrToValuePtr<void>(StructMemory), SourceMemory);
		}
	}
}

bool ReadNumericStructProperty(const UScriptStruct* Struct, const void* StructMemory, const TCHAR* PropertyName,
                               double& OutValue)
{
	if (const FNumericProperty* Property = CastField<FNumericProperty>(FindStructPropertyByName(Struct, PropertyName)))
	{
		const void* ValuePtr = Property->ContainerPtrToValuePtr<const void>(StructMemory);
		OutValue = Property->IsFloatingPoint()
			           ? Property->GetFloatingPointPropertyValue(ValuePtr)
			           : static_cast<double>(Property->GetSignedIntPropertyValue(ValuePtr));
		return true;
	}

	return false;
}

bool ReadIntegralStructProperty(const UScriptStruct* Struct, const void* StructMemory, const TCHAR* PropertyName,
                                int64& OutValue)
{
	const FProperty* Property = FindStructPropertyByName(Struct, PropertyName);
	if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		OutValue = EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(
			EnumProperty->ContainerPtrToValuePtr<const void>(StructMemory));
		return true;
	}

	if (const FNumericProperty* NumericProperty = CastField<FNumericProperty>(Property))
	{
		OutValue = NumericProperty->GetSignedIntPropertyValue(
			NumericProperty->ContainerPtrToValuePtr<const void>(StructMemory));
		return true;
	}

	return false;
}

bool IsTraversalChooserInputStruct(const UScriptStruct* Struct)
{
	return HasStructProperty(Struct, TEXT("DistanceToLedge")) &&
		HasStructProperty(Struct, TEXT("Speed")) &&
		HasStructProperty(Struct, TEXT("PoseHistory"));
}

bool IsTraversalChooserOutputStruct(const UScriptStruct* Struct)
{
	return HasStructProperty(Struct, TEXT("ActionType")) &&
		(HasStructProperty(Struct, TEXT("MontageStartTime")) ||
			HasStructProperty(Struct, TEXT("OutputStartTime")) ||
			HasStructProperty(Struct, TEXT("StartTime"))) &&
		!HasStructProperty(Struct, TEXT("DistanceToLedge"));
}

void FillTraversalChooserInputStruct(const FTraversalChooserInputs& Source, const UScriptStruct* Struct, void* StructMemory)
{
	SetIntegralStructProperty(Struct, StructMemory, TEXT("ActionType"), static_cast<int64>(Source.ActionType));
	SetBoolStructProperty(Struct, StructMemory, TEXT("HasFrontLedge"), Source.HasFrontLedge);
	SetBoolStructProperty(Struct, StructMemory, TEXT("HasBackLedge"), Source.HasBackLedge);
	SetBoolStructProperty(Struct, StructMemory, TEXT("HasBackFloor"), Source.HasBackFloor);
	SetNumericStructProperty(Struct, StructMemory, TEXT("ObstacleHeight"), Source.ObstacleHeight);
	SetNumericStructProperty(Struct, StructMemory, TEXT("ObstacleDepth"), Source.ObstacleDepth);
	SetNumericStructProperty(Struct, StructMemory, TEXT("BackLedgeHeight"), Source.BackLedgeHeight);
	SetNumericStructProperty(Struct, StructMemory, TEXT("DistanceToLedge"), Source.DistanceToLedge);
	SetIntegralStructProperty(Struct, StructMemory, TEXT("MovementMode"), Source.MovementMode.GetValue());
	SetIntegralStructProperty(Struct, StructMemory, TEXT("Gait"), Source.Gait.GetValue());
	SetNumericStructProperty(Struct, StructMemory, TEXT("Speed"), Source.Speed);
	SetStructPropertyValue(Struct, StructMemory, TEXT("PoseHistory"), FPoseHistoryReference::StaticStruct(),
	                       &Source.PoseHistory);
}

UObject* ResolveChooserObjectContext(UClass* ExpectedClass, UAnimInstance* AnimInstance,
                                     USkeletalMeshComponent* MeshComp, AActor* Owner)
{
	if (!ExpectedClass)
	{
		return AnimInstance;
	}

	if (AnimInstance && AnimInstance->IsA(ExpectedClass))
	{
		return AnimInstance;
	}

	if (Owner && Owner->IsA(ExpectedClass))
	{
		return Owner;
	}

	if (MeshComp && MeshComp->IsA(ExpectedClass))
	{
		return MeshComp;
	}

	return AnimInstance;
}
}

UTraversalComponent::UTraversalComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	MinLedgeWidth = 30.0f;
	bPersistentShowTrace = false;
	bShowTrace = false;
	bTraceComplex = true;
	MinFrontLedgeDepth = 37.522631;

	bIsDoingTraversalAction = false;
	BannedTags.Add("Banned", ETraversalActionType::None);
	BannedTags.Add("Vault", ETraversalActionType::Vault);
	BannedTags.Add("Mantle", ETraversalActionType::Mantle);
	BannedTags.Add("Hurdle", ETraversalActionType::Hurdle);

	static ConstructorHelpers::FObjectFinder<UChooserTable> ChooserFinder(
		TEXT("/MotionMatchingInCpp/Characters/UEFN_Mannequin/Animations/Traversal/CHT_TraversalMontages.CHT_TraversalMontages"));
	if (ChooserFinder.Succeeded())
	{
		TraversalMontagesChooser = ChooserFinder.Object;
	}
}

FTraversalCheckInputs UTraversalComponent::BuildTraversalCheckInputs() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement) return FTraversalCheckInputs();

	const FVector Forward = Character->GetActorForwardVector();
	if (Movement->IsFalling() || Movement->IsFlying())
	{
		return FTraversalCheckInputs(Forward, StandingReach, FVector::ZeroVector,
			FVector(0, 0, AirEndHeight), 30, 86);
	}

	const double Speed = FVector::DotProduct(Movement->Velocity, Forward);
	const double Reach = FMath::Lerp(StandingReach, RunningReach, FMath::Clamp(Speed / 500.0, 0.0, 1.0));
	return FTraversalCheckInputs(Forward, Reach, FVector::ZeroVector, FVector::ZeroVector, 30, 60);
}

void UTraversalComponent::PerformTraversalAction()
{
	BeginTraversal(TraversalResult);
}

bool UTraversalComponent::BeginTraversal(const FTraversalCheckResult& Candidate)
{
	if (bIsDoingTraversalAction || bFinishing || !RefreshCharacterProperties() ||
		!IsValid(CharacterProperties.MotionWarping) || !IsValid(Candidate.ChosenMontage) ||
		!Candidate.HitComponent || !CharacterProperties.Mesh->GetAnimInstance()) return false;

	auto* OwnerCharacter = Cast<ACharacter>(GetOwner());
	auto* Movement = OwnerCharacter ? OwnerCharacter->GetCharacterMovement() : nullptr;
	auto* Provider = Cast<IAbilitySystemInterface>(OwnerCharacter);
	auto* ASC = Provider ? Provider->GetAbilitySystemComponent() : nullptr;
	if (!Movement || !ASC) return false;

	UPlayMontageHelpers* Helper = UPlayMontageHelpers::Create(CharacterProperties.Mesh, Candidate.ChosenMontage);
	if (!Helper) return false;

	const uint32 Id = ++ActionId;
	ActiveMontageHelper = Helper;
	TraversalResult = Candidate;
	ActiveAbilitySystem = ASC;
	PreviousMode = Movement->MovementMode;
	PreviousCustomMode = Movement->CustomMovementMode;
	bIsDoingTraversalAction = true;
	Helper->OnMontageCompleted.AddWeakLambda(this, [this, Id](UAnimMontage*) { FinishTraversal(Id, true); });
	auto Abort = [this, Id](UAnimMontage*) { FinishTraversal(Id, false); };
	Helper->OnMontageInterrupted.AddWeakLambda(this, Abort);
	Helper->OnMontageCancelled.AddWeakLambda(this, Abort);
	Helper->OnMontageFailed.AddWeakLambda(this, Abort);

	SetWarpTargets();
	UCapsuleComponent* Capsule = CharacterProperties.Capsule;
	bAddedIgnore = !Capsule->GetMoveIgnoreComponents().Contains(Candidate.HitComponent);
	if (bAddedIgnore) Capsule->IgnoreComponentWhenMoving(Candidate.HitComponent, true);
	OnTraversalStateChanged.Broadcast(true);
	ASC->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Abilities.Traversal")));
	if (ActiveMontageHelper != Helper) return false;
	Movement->SetMovementMode(MOVE_Flying);
	if (ActiveMontageHelper != Helper) return false;

	// Preserve root motion. A zero translation scale cancels the montage displacement.
	Helper->Play(Candidate.PlayRate, NAME_None, 1.f, Candidate.StartTime, true);
	if (ActiveMontageHelper == Helper && Helper->IsActive()) return true;
	FinishTraversal(Id, false);
	return false;
}

void UTraversalComponent::FinishTraversal(uint32 Id, bool bCompleted)
{
	if (Id != ActionId || !bIsDoingTraversalAction || bFinishing) return;
	TGuardValue<bool> Guard(bFinishing, true);
	ActiveMontageHelper = nullptr;
	bIsDoingTraversalAction = false;

	if (auto* Warp = CharacterProperties.MotionWarping.Get(); IsValid(Warp))
	{
		Warp->RemoveWarpTarget(TEXT("FrontLedge"));
		Warp->RemoveWarpTarget(TEXT("BackLedge"));
		Warp->RemoveWarpTarget(TEXT("BackFloor"));
	}
	if (bAddedIgnore && IsValid(CharacterProperties.Capsule) && IsValid(TraversalResult.HitComponent))
	{
		CharacterProperties.Capsule->IgnoreComponentWhenMoving(TraversalResult.HitComponent, false);
	}
	bAddedIgnore = false;
	OnTraversalStateChanged.Broadcast(false);

	if (auto* Character = Cast<ACharacter>(GetOwner()))
	{
		if (auto* Movement = Character->GetCharacterMovement(); Movement && Movement->IsFlying())
		{
			if (bCompleted)
				Movement->SetMovementMode(TraversalResult.ActionType == ETraversalActionType::Vault ? MOVE_Falling : MOVE_Walking);
			else
				Movement->SetMovementMode(PreviousMode, PreviousCustomMode);
		}
	}
	if (auto* ASC = ActiveAbilitySystem.Get())
	{
		ASC->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Abilities.Traversal")));
	}
	ActiveAbilitySystem.Reset();
	if (!bCompleted) TraversalResult = FTraversalCheckResult();
}

void UTraversalComponent::CancelTraversal()
{
	const uint32 Id = ActionId;
	if (ActiveMontageHelper) ActiveMontageHelper->CancelMontage();
	FinishTraversal(Id, false);
}

void UTraversalComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	CancelTraversal();
	Super::EndPlay(Reason);
}

void UTraversalComponent::ServerRequestTraversal_Implementation(uint32 RequestId,
	ETraversalActionType PredictedAction, FVector_NetQuantize FrontLedge)
{
	// Only the server supplies the montage, timing, hit component and warp targets.
	FTraversalCheckResult Candidate;
	if (!RequestId || EvaluateTraversal(BuildTraversalCheckInputs(), Candidate) != ETraversalAttempt::Ready ||
		Candidate.ActionType != PredictedAction || !Candidate.FrontLedgeLocation.Equals(FrontLedge, 30.) ||
		!BeginTraversal(Candidate))
	{
		ClientRejectTraversal(RequestId);
		return;
	}
	MulticastTraversal(RequestId, Candidate);
}

void UTraversalComponent::ClientRejectTraversal_Implementation(uint32 RequestId)
{
	if (PendingPrediction != RequestId) return;
	PendingPrediction = 0;
	if (ActionId == RequestId) CancelTraversal();
}

void UTraversalComponent::MulticastTraversal_Implementation(uint32 RequestId, const FTraversalCheckResult& Result)
{
	if (GetOwner()->HasAuthority()) return;
	if (RequestId && GetOwner()->GetLocalRole() == ROLE_AutonomousProxy)
	{
		if (PendingPrediction != RequestId) return;
		PendingPrediction = 0;
		if (!bIsDoingTraversalAction || ActionId != RequestId) return;
		UAnimInstance* Anim = IsValid(CharacterProperties.Mesh) ? CharacterProperties.Mesh->GetAnimInstance() : nullptr;
		UAnimMontage* Montage = Result.ChosenMontage;
		if (Anim && IsValid(Montage) && TraversalResult.ChosenMontage == Montage &&
			TraversalResult.HitComponent == Result.HitComponent && Anim->Montage_IsActive(Montage))
		{
			// 保留预测期间已经播放的时间，按服务端起点和速率校正进度。
			if (!FMath::IsNearlyEqual(TraversalResult.StartTime, Result.StartTime) ||
				!FMath::IsNearlyEqual(TraversalResult.PlayRate, Result.PlayRate))
			{
				const double Elapsed = TraversalResult.PlayRate > 0.0
					? FMath::Max(0.0, (Anim->Montage_GetPosition(Montage) - TraversalResult.StartTime) / TraversalResult.PlayRate)
					: 0.0;
				const double Position = Result.StartTime + Elapsed * Result.PlayRate;
				Anim->Montage_SetPlayRate(Montage, Result.PlayRate);
				Anim->Montage_SetPosition(Montage, FMath::Clamp(Position, 0.0, double(Montage->GetPlayLength())));
			}
			TraversalResult = Result;
			SetWarpTargets();
			return;
		}
	}
	if (bIsDoingTraversalAction) CancelTraversal();
	BeginTraversal(Result);
}

void UTraversalComponent::TryTraversalAction(FTraversalCheckInputs Inputs, TEnumAsByte<EDrawDebugTrace::Type> DebugType,
                                             bool& TraversalCheckFailed, bool& MontageSelectionFailed)
{
	const ETraversalAttempt Status = TryStartTraversal(Inputs, DebugType);
	TraversalCheckFailed = Status != ETraversalAttempt::Started;
	MontageSelectionFailed = Status == ETraversalAttempt::NoMontage || Status == ETraversalAttempt::PlaybackFailed;
}

ETraversalAttempt UTraversalComponent::TryStartTraversal(const FTraversalCheckInputs& Inputs, EDrawDebugTrace::Type DebugType)
{
	FTraversalCheckResult Candidate;
	if (GetOwner()->GetLocalRole() == ROLE_SimulatedProxy) return ETraversalAttempt::Blocked;
	const ETraversalAttempt Status = EvaluateTraversal(Inputs, Candidate, DebugType);
	if (Status != ETraversalAttempt::Ready) return Status;
	if (!BeginTraversal(Candidate)) return ETraversalAttempt::PlaybackFailed;
	if (GetNetMode() != NM_Standalone)
	{
		if (GetOwner()->HasAuthority())
		{
			MulticastTraversal(0, Candidate);
		}
		else
		{
			PendingPrediction = ActionId;
			ServerRequestTraversal(ActionId, Candidate.ActionType, Candidate.FrontLedgeLocation);
		}
	}
	return ETraversalAttempt::Started;
}

bool UTraversalComponent::RefreshCharacterProperties()
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner)) return false;
	if (Owner->GetClass()->ImplementsInterface(UInterface_PlayerCharacter::StaticClass()))
	{
		CharacterProperties = IInterface_PlayerCharacter::Execute_GetCharacterPropertiesForTraversal(Owner);
	}
	return IsValid(CharacterProperties.Mesh) && IsValid(CharacterProperties.Capsule);
}

ETraversalAttempt UTraversalComponent::EvaluateTraversal(const FTraversalCheckInputs& Inputs,
	FTraversalCheckResult& OutResult, EDrawDebugTrace::Type DebugType)
{
	OutResult = FTraversalCheckResult();
	if (bIsDoingTraversalAction || bFinishing) return ETraversalAttempt::Busy;
	if (!RefreshCharacterProperties()) return ETraversalAttempt::InvalidOwner;
	if (const auto* Policy = Cast<IInterface_PlayerCharacter>(GetOwner()); Policy && !Policy->CanStartTraversal())
	{
		return ETraversalAttempt::Blocked;
	}

	FTraversalCheckResult Candidate;
	TArray<FName> Tags;
	const ETraversalAttempt Probe = DetectObstacle(Inputs, DebugType, Candidate, Tags);
	if (Probe != ETraversalAttempt::Ready) return Probe;
	if (!SelectMontage(Candidate)) return ETraversalAttempt::NoMontage;
	if (TagCompare(Tags, Candidate.ActionType)) return ETraversalAttempt::Banned;
	OutResult = MoveTemp(Candidate);
	return ETraversalAttempt::Ready;
}

ETraversalAttempt UTraversalComponent::DetectObstacle(const FTraversalCheckInputs& Inputs,
	EDrawDebugTrace::Type DebugType, FTraversalCheckResult& TraversalCheckResult, TArray<FName>& TagsToCompare)
{
	const FVector ActorLocation = GetOwner()->GetActorLocation();
	FHitResult ObstacleHit;
	const int32 DrawDebugLevel = UKismetSystemLibrary::GetConsoleVariableIntValue(TEXT("DDCvar.Traversal.DrawDebugLevel"));
	const float DrawDebugDuration = UKismetSystemLibrary::GetConsoleVariableFloatValue(TEXT("DDCvar.Traversal.DrawDebugDuration"));
	const FVector SweepStart = ActorLocation + Inputs.TraceOriginOffset;
	// End = Start + (Inputs.TraceForwardDirection * Inputs.TraceForwardDistance) + Inputs.TraceEndOffset
	const FVector SweepEnd = SweepStart +
		(Inputs.TraceForwardDirection * Inputs.TraceForwardDistance) +
		Inputs.TraceEndOffset;

	TArray<AActor*> ActorsToIgnore;
	EDrawDebugTrace::Type InitialDebugDrawType = (DrawDebugLevel >= 2)
		                                             ? static_cast<EDrawDebugTrace::Type>(DebugType)
		                                             : EDrawDebugTrace::None;
	bool bInitialHit = UKismetSystemLibrary::CapsuleTraceSingle(
		this, SweepStart, SweepEnd, Inputs.TraceRadius, Inputs.TraceHalfHeight,
		UEngineTypes::ConvertToTraceType(ECC_Visibility), bTraceComplex, ActorsToIgnore,
		InitialDebugDrawType, ObstacleHit, true,
		FLinearColor::Black, FLinearColor::Black, DrawDebugDuration);

	if (!bInitialHit)
	{
		return ETraversalAttempt::NoObstacle;
	}

	if (AActor* HitActor = ObstacleHit.GetActor())
	{
		for (const FName& Tag : HitActor->Tags)
		{
			if (Tag == FName(TEXT("CantTraversal")))
			{
				return ETraversalAttempt::Banned;
			}
		}
	}

	TagsToCompare = ObstacleHit.GetActor() ? ObstacleHit.GetActor()->Tags : TArray<FName>();
	if (UPrimitiveComponent* HitComp = ObstacleHit.GetComponent())
	{
		TagsToCompare.Append(HitComp->ComponentTags);
	}

	TraversalCheckResult.HitComponent = ObstacleHit.GetComponent();

	UTraversalCalculationsFunctionLibrary::TryAndCalculateLedges(this, ObstacleHit, TraversalCheckResult);

	if (DrawDebugLevel >= 1)
	{
		if (TraversalCheckResult.bHasFrontLedge)
		{
			UKismetSystemLibrary::DrawDebugSphere(this, TraversalCheckResult.FrontLedgeLocation, 10.0f, 12,
			                                      FLinearColor::Green, DrawDebugDuration, 1.0f);
		}
		if (TraversalCheckResult.bHasBackLedge)
		{
			UKismetSystemLibrary::DrawDebugSphere(this, TraversalCheckResult.BackLedgeLocation, 10.0f, 12,
			                                      FLinearColor(0.0f, 0.639368f, 1.0f, 1.0f), DrawDebugDuration, 1.0f);
		}
	}

	if (!TraversalCheckResult.bHasFrontLedge)
	{
		return ETraversalAttempt::InvalidLedge;
	}

	return CheckClearance(DebugType, TraversalCheckResult)
		? ETraversalAttempt::Ready : ETraversalAttempt::NoClearance;
}

bool UTraversalComponent::CheckClearance(EDrawDebugTrace::Type DebugType, FTraversalCheckResult& TraversalCheckResult)
{
	const FVector ActorLocation = GetOwner()->GetActorLocation();
	const float CapsuleRadius = CharacterProperties.Capsule->GetScaledCapsuleRadius();
	const float CapsuleHalfHeight = CharacterProperties.Capsule->GetScaledCapsuleHalfHeight();
	const TArray<AActor*> ActorsToIgnore;
	const int32 DrawDebugLevel = UKismetSystemLibrary::GetConsoleVariableIntValue(TEXT("DDCvar.Traversal.DrawDebugLevel"));
	const float DrawDebugDuration = UKismetSystemLibrary::GetConsoleVariableFloatValue(TEXT("DDCvar.Traversal.DrawDebugDuration"));
	const FVector HasRoomCheck_FrontLedgeLocation = TraversalCheckResult.FrontLedgeLocation
		+ (TraversalCheckResult.FrontLedgeNormal * (CapsuleRadius + 2.0))
		+ FVector(0.0, 0.0, CapsuleHalfHeight + 2.0);

	FHitResult FrontRoomHitResult;
	EDrawDebugTrace::Type FrontRoomDebugDrawType = (DrawDebugLevel >= 3)
		                                               ? static_cast<EDrawDebugTrace::Type>(DebugType)
		                                               : EDrawDebugTrace::None;
	UKismetSystemLibrary::CapsuleTraceSingle(
		this, ActorLocation, HasRoomCheck_FrontLedgeLocation, CapsuleRadius, CapsuleHalfHeight,
		UEngineTypes::ConvertToTraceType(ECC_Visibility), bTraceComplex, ActorsToIgnore,
		FrontRoomDebugDrawType, FrontRoomHitResult, true,
		FLinearColor::Red, FLinearColor::Green, DrawDebugDuration);
	const bool bFrontRoomBlocked = FrontRoomHitResult.bBlockingHit || FrontRoomHitResult.bStartPenetrating;

	// HasRoom passes only when the sweep reaches the target without blocking or starting overlapped.
	if (bFrontRoomBlocked)
	{
		TraversalCheckResult.bHasFrontLedge = false;
		return false;
	}

	// ObstacleHeight = Abs((ActorLocation.Z - CapsuleHalfHeight) - FrontLedgeLocation.Z)
	const double ActorBaseZ = ActorLocation.Z - CapsuleHalfHeight;
	TraversalCheckResult.ObstacleHeight = FMath::Abs(ActorBaseZ - TraversalCheckResult.FrontLedgeLocation.Z);

	const FVector HasRoomCheck_BackLedgeLocation = TraversalCheckResult.BackLedgeLocation
		+ (TraversalCheckResult.BackLedgeNormal * (CapsuleRadius + 2.0))
		+ FVector(0.0, 0.0, CapsuleHalfHeight + 2.0);

	FHitResult BackRoomHitResult;
	EDrawDebugTrace::Type BackRoomDebugDrawType = (DrawDebugLevel >= 3)
		                                              ? static_cast<EDrawDebugTrace::Type>(DebugType)
		                                              : EDrawDebugTrace::None;
	bool bBackRoomHit = UKismetSystemLibrary::CapsuleTraceSingle(
		this, HasRoomCheck_FrontLedgeLocation, HasRoomCheck_BackLedgeLocation, CapsuleRadius, CapsuleHalfHeight,
		UEngineTypes::ConvertToTraceType(ECC_Visibility), bTraceComplex, ActorsToIgnore,
		BackRoomDebugDrawType, BackRoomHitResult, true,
		FLinearColor::Red, FLinearColor::Green, DrawDebugDuration);

	if (!bBackRoomHit)
	{
		// ObstacleDepth = VectorLengthXY(FrontLedgeLocation - BackLedgeLocation)
		TraversalCheckResult.ObstacleDepth = FVector::DistXY(
			TraversalCheckResult.FrontLedgeLocation, TraversalCheckResult.BackLedgeLocation);

		const FVector BackFloorEnd = (TraversalCheckResult.BackLedgeLocation
				+ (TraversalCheckResult.BackLedgeNormal * (CapsuleRadius + 2.0)))
			- FVector(0.0, 0.0, 50.0);

		FHitResult BackFloorHitResult;
		EDrawDebugTrace::Type BackFloorDebugDrawType = (DrawDebugLevel >= 3)
			                                               ? static_cast<EDrawDebugTrace::Type>(DebugType)
			                                               : EDrawDebugTrace::None;
		bool bBackFloorHit = UKismetSystemLibrary::CapsuleTraceSingle(
			this, HasRoomCheck_BackLedgeLocation, BackFloorEnd, CapsuleRadius, CapsuleHalfHeight,
			UEngineTypes::ConvertToTraceType(ECC_Visibility), bTraceComplex, ActorsToIgnore,
			BackFloorDebugDrawType, BackFloorHitResult, true,
			FLinearColor::Red, FLinearColor::Green, DrawDebugDuration);

		if (bBackFloorHit)
		{
			TraversalCheckResult.bHasBackFloor = true;
			TraversalCheckResult.BackFloorLocation = BackFloorHitResult.ImpactPoint;
			// BackLedgeHeight = Abs(ImpactPoint.Z - BackLedgeLocation.Z)
			TraversalCheckResult.BackLedgeHeight = FMath::Abs(
				BackFloorHitResult.ImpactPoint.Z - TraversalCheckResult.BackLedgeLocation.Z);
		}
		else
		{
			TraversalCheckResult.bHasBackFloor = false;
		}
	}
	else
	{
		// Measure the usable top up to the obstruction, not the initial wall hit.
		TraversalCheckResult.ObstacleDepth = FVector::DistXY(
			BackRoomHitResult.ImpactPoint, TraversalCheckResult.FrontLedgeLocation);
		TraversalCheckResult.bHasBackLedge = false;
	}

	return true;
}

bool UTraversalComponent::SelectMontage(FTraversalCheckResult& TraversalCheckResult)
{
	const int32 DrawDebugLevel = UKismetSystemLibrary::GetConsoleVariableIntValue(TEXT("DDCvar.Traversal.DrawDebugLevel"));
	USkeletalMeshComponent* MeshComp = CharacterProperties.Mesh;
	if (!MeshComp)
	{

		return false;
	}
	UAnimInstance* AnimInstance = MeshComp->GetAnimInstance();
	if (!AnimInstance)
	{
		return false;
	}

	const bool bAnimInstanceImplementsMotionMatching =
		AnimInstance && AnimInstance->GetClass()->ImplementsInterface(UInterface_MotionMatching::StaticClass());
	if (bAnimInstanceImplementsMotionMatching)
	{
		// InteractionTransform = MakeTransform(FrontLedgeLocation, MakeRotFromZ(FrontLedgeNormal), FVector(1,1,1))
		const FTransform InteractionTransform(
			UKismetMathLibrary::MakeRotFromZ(TraversalCheckResult.FrontLedgeNormal),
			TraversalCheckResult.FrontLedgeLocation,
			FVector::OneVector);
		IInterface_MotionMatching::Execute_SetInteractionTransform(AnimInstance, InteractionTransform);
	}

	FPoseHistoryReference PoseHistory;
	if (bAnimInstanceImplementsMotionMatching)
	{
		PoseHistory = IInterface_MotionMatching::Execute_GetPoseHistory(AnimInstance);
	}

	const FVector MeshWorldLocation = MeshComp->GetComponentLocation();
	const double DistanceToLedge = FVector::Distance(TraversalCheckResult.FrontLedgeLocation, MeshWorldLocation);

	// 评估 Chooser 表，动作类型由输出参数确定。
	if (!TraversalMontagesChooser)
	{
		return false;
	}

	FTraversalChooserInputs ChooserInputs(
		TraversalCheckResult.ActionType,
		TraversalCheckResult.bHasFrontLedge,
		TraversalCheckResult.bHasBackLedge,
		TraversalCheckResult.bHasBackFloor,
		TraversalCheckResult.ObstacleHeight,
		TraversalCheckResult.ObstacleDepth,
		TraversalCheckResult.BackLedgeHeight,
		DistanceToLedge,
		CharacterProperties.MovementMode,
		CharacterProperties.Gait,
		CharacterProperties.Speed,
		PoseHistory);

	FChooserEvaluationContext ChooserContext;
	TArray<FInstancedStruct> ChooserStructParams;
	ChooserStructParams.Reserve(TraversalMontagesChooser->GetContextData().Num());
	FTraversalChooserOutputs NativeChooserOutputs;
	int32 OutputContextIndex = INDEX_NONE;

	const TConstArrayView<FInstancedStruct> ContextData = TraversalMontagesChooser->GetContextData();
	if (ContextData.Num() > 0)
	{
		for (int32 ContextIndex = 0; ContextIndex < ContextData.Num(); ++ContextIndex)
		{
			const FInstancedStruct& ContextEntry = ContextData[ContextIndex];
			if (const FContextObjectTypeClass* ClassContext = ContextEntry.GetPtr<FContextObjectTypeClass>())
			{
				ChooserContext.AddObjectParam(ResolveChooserObjectContext(
					ClassContext->Class,
					AnimInstance,
					MeshComp,
					GetOwner()));
				continue;
			}

			if (const FContextObjectTypeStruct* StructContext = ContextEntry.GetPtr<FContextObjectTypeStruct>())
			{
				UScriptStruct* ExpectedStruct = StructContext->Struct;
				if (!ExpectedStruct)
				{
					continue;
				}

				FInstancedStruct& StructParam = ChooserStructParams.AddDefaulted_GetRef();
				StructParam.InitializeAs(ExpectedStruct);

				if (IsTraversalChooserInputStruct(ExpectedStruct))
				{
					FillTraversalChooserInputStruct(ChooserInputs, ExpectedStruct, StructParam.GetMutableMemory());
				}

				if (StructContext->Direction != EContextObjectDirection::Read &&
					IsTraversalChooserOutputStruct(ExpectedStruct))
				{
					OutputContextIndex = ContextIndex;
				}

				ChooserContext.AddStructViewParam(FStructView(ExpectedStruct, StructParam.GetMutableMemory()));
			}
		}
	}
	else
	{
		ChooserContext.AddObjectParam(AnimInstance);
		ChooserContext.AddStructParam(ChooserInputs);
		ChooserContext.AddStructParam(NativeChooserOutputs);
		OutputContextIndex = 2;
	}

	UObject* ChooserResult = nullptr;
	const UChooserTable* ChooserTablePtr = TraversalMontagesChooser.Get();
	auto ChooserCallback = FObjectChooserBase::FObjectChooserIteratorCallback::CreateLambda(
		[&ChooserResult](UObject* InObject) -> FObjectChooserBase::EIteratorStatus
		{
			ChooserResult = InObject;
			return FObjectChooserBase::EIteratorStatus::Stop;
		});
	UChooserTable::EvaluateChooser(ChooserContext, ChooserTablePtr, ChooserCallback);

	UAnimMontage* ChosenMontage = Cast<UAnimMontage>(ChooserResult);

	if (ChooserContext.Params.IsValidIndex(OutputContextIndex) && ChooserContext.Params[OutputContextIndex].IsValid())
	{
		const FStructView& OutputView = ChooserContext.Params[OutputContextIndex];

		int64 OutputActionType = static_cast<int64>(TraversalCheckResult.ActionType);
		if (ReadIntegralStructProperty(OutputView.GetScriptStruct(), OutputView.GetMemory(), TEXT("ActionType"), OutputActionType))
		{
			TraversalCheckResult.ActionType = static_cast<ETraversalActionType>(static_cast<uint8>(OutputActionType));
		}

		double OutputStartTime = TraversalCheckResult.StartTime;
		const bool bReadStartTime =
			ReadNumericStructProperty(OutputView.GetScriptStruct(), OutputView.GetMemory(), TEXT("MontageStartTime"), OutputStartTime) ||
			ReadNumericStructProperty(OutputView.GetScriptStruct(), OutputView.GetMemory(), TEXT("OutputStartTime"), OutputStartTime) ||
			ReadNumericStructProperty(OutputView.GetScriptStruct(), OutputView.GetMemory(), TEXT("StartTime"), OutputStartTime);
		if (bReadStartTime)
		{
			TraversalCheckResult.StartTime = OutputStartTime;
		}
	}
	else
	{
		UE_LOG(LogTraversalComponent, Warning,
		       TEXT("TryTraversalAction: Chooser output context not found. Table=%s ContextCount=%d OutputIndex=%d"),
		       *GetNameSafe(TraversalMontagesChooser),
		       ContextData.Num(),
		       OutputContextIndex);
	}

	const bool bAirborne = CharacterProperties.MovementMode == InAir;
	const bool bApproaching = CharacterProperties.MovementMode == OnGround && CharacterProperties.Speed > 0.;
	if (IsValid(ChosenMontage) && CharacterProperties.Capsule && (bAirborne || bApproaching))
	{
		const double Distance = FVector::DistXY(TraversalCheckResult.FrontLedgeLocation, GetOwner()->GetActorLocation());
		TraversalCheckResult.StartTime = MatchApproach(ChosenMontage, TraversalCheckResult.StartTime,
			Distance, CharacterProperties.Capsule->GetScaledCapsuleRadius(), bAirborne);
	}
	TraversalCheckResult.ChosenMontage = ChosenMontage;
	TraversalCheckResult.PlayRate = 1.0;
	UE_LOG(LogTraversalComponent, Log,
	       TEXT("TryTraversalAction: Chooser selected montage. Table=%s Result=%s Action=%s StartTime=%.3f ContextCount=%d OutputIndex=%d"),
	       *GetNameSafe(TraversalMontagesChooser),
	       *GetNameSafe(ChosenMontage),
	       *TraversalActionToString(TraversalCheckResult.ActionType),
	       TraversalCheckResult.StartTime,
	       ContextData.Num(),
	       OutputContextIndex);

	if (DrawDebugLevel >= 1)
	{
		const FString DebugString = FString::Printf(
			TEXT(
				"Has Front Ledge: %s\r\nHas Back Ledge: %s\r\nHas Back Floor: %s\r\nObstacle Height: %f\r\nObstacle Depth: %f\r\nBack Ledge Height: %f"),
			TraversalCheckResult.bHasFrontLedge ? TEXT("true") : TEXT("false"),
			TraversalCheckResult.bHasBackLedge ? TEXT("true") : TEXT("false"),
			TraversalCheckResult.bHasBackFloor ? TEXT("true") : TEXT("false"),
			TraversalCheckResult.ObstacleHeight,
			TraversalCheckResult.ObstacleDepth,
			TraversalCheckResult.BackLedgeHeight);
		UKismetSystemLibrary::PrintString(this, DebugString, true, false, FLinearColor(0.0f, 0.66f, 1.0f, 1.0f), 2.0f,
		                                  TEXT("Traversal 1"));

		const FString DebugString2 = FString::Printf(TEXT("%s\r\n%s"),
		                                             *UEnum::GetValueAsString(TraversalCheckResult.ActionType),
		                                             ChosenMontage ? *ChosenMontage->GetName() : TEXT("None"));
		UKismetSystemLibrary::PrintString(this, DebugString2, true, false, FLinearColor(1.0f, 0.0f, 0.824021f, 1.0f),
		                                  2.0f, TEXT("Traversal 2"));
	}

	return TraversalCheckResult.ActionType != ETraversalActionType::None && IsValid(ChosenMontage);
}

void UTraversalComponent::SetWarpTargets()
{

	UMotionWarpingComponent* MotionWarping = CharacterProperties.MotionWarping;
	if (!MotionWarping)
	{
		UE_LOG(LogTraversalComponent, Warning, TEXT("SetWarpTargets: MotionWarping component is null."));
		return;
	}

	const ETraversalActionType ActionType = TraversalResult.ActionType;
	UAnimMontage* ChosenMontage = TraversalResult.ChosenMontage;
	UE_LOG(LogTraversalComponent, Verbose,
	       TEXT("SetWarpTargets: Begin. Action=%s Montage=%s Front=%s Back=%s BackFloor=%s"),
	       *TraversalActionToString(ActionType),
	       *GetNameSafe(ChosenMontage),
	       *TraversalResult.FrontLedgeLocation.ToCompactString(),
	       *TraversalResult.BackLedgeLocation.ToCompactString(),
	       *TraversalResult.BackFloorLocation.ToCompactString());

	double AnimatedDistanceFromFrontLedgeToBackLedge = 0.0;
	double AnimatedDistanceFromFrontLedgeToBackFloor = 0.0;

	const FVector FrontLedgeLocation = TraversalResult.FrontLedgeLocation;
	const FVector FrontLedgeNormal = TraversalResult.FrontLedgeNormal;
	const FVector TargetLocation = FrontLedgeLocation + FVector(0.0, 0.0, 0.5);
	const FVector ForwardVector = -FrontLedgeNormal;
	const FRotator TargetRotation = UKismetMathLibrary::MakeRotFromX(ForwardVector);
	MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("FrontLedge"), TargetLocation, TargetRotation);
	UE_LOG(LogTraversalComponent, Verbose,
	       TEXT("SetWarpTargets: FrontLedge target. Location=%s Rotation=%s"),
	       *TargetLocation.ToCompactString(),
	       *TargetRotation.ToCompactString());

	const double DetectedDistanceFromFrontLedgeToBackLedge =
		FVector(TraversalResult.BackLedgeLocation - FrontLedgeLocation).Size2D();

	const bool bIsHurdleOrVault = (ActionType == ETraversalActionType::Hurdle) || (ActionType == ETraversalActionType::Vault);

	if (!bIsHurdleOrVault)
	{
		MotionWarping->RemoveWarpTarget(TEXT("BackLedge"));
		UE_LOG(LogTraversalComponent, Verbose,
		       TEXT("SetWarpTargets: Removed BackLedge target because action does not use it. Action=%s"),
		       *TraversalActionToString(ActionType));
	}
	else
	{
		if (!ChosenMontage)
		{
			UE_LOG(LogTraversalComponent, Warning, TEXT("SetWarpTargets: ChosenMontage is null for BackLedge."));
			MotionWarping->RemoveWarpTarget(TEXT("BackLedge"));
		}
		else
		{
			TArray<FMotionWarpingWindowData> WarpWindows;
			UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(
				ChosenMontage, TEXT("BackLedge"), WarpWindows);

			if (WarpWindows.IsEmpty())
			{
				if (ActionType == ETraversalActionType::Hurdle)
				{
					AnimatedDistanceFromFrontLedgeToBackLedge = DetectedDistanceFromFrontLedgeToBackLedge;
					UE_LOG(LogTraversalComponent, Log,
					       TEXT("SetWarpTargets: No BackLedge window for Hurdle montage %s; using detected ledge distance %.2f for BackFloor calculation."),
					       *GetNameSafe(ChosenMontage),
					       AnimatedDistanceFromFrontLedgeToBackLedge);
				}
				else
				{
					UE_LOG(LogTraversalComponent, Warning,
					       TEXT("SetWarpTargets: No BackLedge motion warping window found in montage %s."),
					       *GetNameSafe(ChosenMontage));
				}
				MotionWarping->RemoveWarpTarget(TEXT("BackLedge"));
			}
			else
			{
				const FMotionWarpingWindowData& Window = WarpWindows[0];

				float OutValue = 0.0f;
				UAnimationWarpingLibrary::GetCurveValueFromAnimation(ChosenMontage, TEXT("Distance_From_Ledge"),
				                                                     Window.EndTime, OutValue);
				AnimatedDistanceFromFrontLedgeToBackLedge = OutValue;

				const FVector BackLedgeLocation = TraversalResult.BackLedgeLocation;
				MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(
					TEXT("BackLedge"), BackLedgeLocation, FRotator::ZeroRotator);
				UE_LOG(LogTraversalComponent, Verbose,
				       TEXT("SetWarpTargets: BackLedge target. Location=%s AnimatedDistance=%.2f"),
				       *BackLedgeLocation.ToCompactString(),
				       AnimatedDistanceFromFrontLedgeToBackLedge);
			}
		}
	}

	const bool bIsHurdle = (ActionType == ETraversalActionType::Hurdle);

	if (!bIsHurdle)
	{
		MotionWarping->RemoveWarpTarget(TEXT("BackFloor"));
		UE_LOG(LogTraversalComponent, Verbose,
		       TEXT("SetWarpTargets: Removed BackFloor target because action is not Hurdle. Action=%s"),
		       *TraversalActionToString(ActionType));
	}
	else
	{
		if (!ChosenMontage)
		{
			UE_LOG(LogTraversalComponent, Warning, TEXT("SetWarpTargets: ChosenMontage is null for BackFloor."));
			MotionWarping->RemoveWarpTarget(TEXT("BackFloor"));
		}
		else
		{
			TArray<FMotionWarpingWindowData> WarpWindows;
			UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(
				ChosenMontage, TEXT("BackFloor"), WarpWindows);

			if (WarpWindows.IsEmpty())
			{
				UE_LOG(LogTraversalComponent, Warning,
				       TEXT("SetWarpTargets: No BackFloor motion warping window found in montage %s."),
				       *GetNameSafe(ChosenMontage));
				MotionWarping->RemoveWarpTarget(TEXT("BackFloor"));
			}
			else
			{
				const FMotionWarpingWindowData& Window = WarpWindows[0];

				float OutValue = 0.0f;
				UAnimationWarpingLibrary::GetCurveValueFromAnimation(ChosenMontage, TEXT("Distance_From_Ledge"),
				                                                     Window.EndTime, OutValue);
				AnimatedDistanceFromFrontLedgeToBackFloor = OutValue;

				const FVector BackLedgeLocation = TraversalResult.BackLedgeLocation;
				const FVector BackLedgeNormal = TraversalResult.BackLedgeNormal;
				const FVector BackFloorLocation = TraversalResult.BackFloorLocation;

				if (FMath::IsNearlyZero(AnimatedDistanceFromFrontLedgeToBackLedge))
				{
					AnimatedDistanceFromFrontLedgeToBackLedge = DetectedDistanceFromFrontLedgeToBackLedge;
					UE_LOG(LogTraversalComponent, Log,
					       TEXT("SetWarpTargets: BackLedge animated distance was zero; using detected distance %.2f for BackFloor calculation."),
					       AnimatedDistanceFromFrontLedgeToBackLedge);
				}

				FVector BackFloorTargetLocation = BackFloorLocation;
				if (!FMath::IsNearlyZero(AnimatedDistanceFromFrontLedgeToBackFloor))
				{
					const double DistanceDiff = AnimatedDistanceFromFrontLedgeToBackLedge - AnimatedDistanceFromFrontLedgeToBackFloor;
					const FVector OffsetVector = BackLedgeNormal * FMath::Abs(DistanceDiff);
					const FVector AdjustedXY = BackLedgeLocation + OffsetVector;
					BackFloorTargetLocation = FVector(AdjustedXY.X, AdjustedXY.Y, BackFloorLocation.Z);
				}
				else
				{
					UE_LOG(LogTraversalComponent, Warning,
					       TEXT("SetWarpTargets: BackFloor animated distance was zero in montage %s; using detected BackFloor location %s."),
					       *GetNameSafe(ChosenMontage),
					       *BackFloorLocation.ToCompactString());
				}

				MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(
					TEXT("BackFloor"), BackFloorTargetLocation, FRotator::ZeroRotator);
				UE_LOG(LogTraversalComponent, Verbose,
				       TEXT("SetWarpTargets: BackFloor target. Location=%s AnimatedBackLedgeDistance=%.2f AnimatedBackFloorDistance=%.2f"),
				       *BackFloorTargetLocation.ToCompactString(),
				       AnimatedDistanceFromFrontLedgeToBackLedge,
				       AnimatedDistanceFromFrontLedgeToBackFloor);
			}
		}
	}

	UE_LOG(LogTraversalComponent, Verbose,
	       TEXT("SetWarpTargets: End. Action=%s AnimatedBackLedgeDistance=%.2f AnimatedBackFloorDistance=%.2f"),
	       *TraversalActionToString(ActionType),
	       AnimatedDistanceFromFrontLedgeToBackLedge,
	       AnimatedDistanceFromFrontLedgeToBackFloor);
}

void UTraversalComponent::SetMovementMode(TEnumAsByte<EMovementMode> NewMovementMode)
{
	if(ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();
		if (!MovementComponent)
		{
			UE_LOG(LogTraversalComponent, Warning,
			       TEXT("SetMovementMode: CharacterMovement is null. Character=%s RequestedMode=%s"),
			       *GetNameSafe(Character),
			       *MovementModeToString(NewMovementMode.GetValue()));
			return;
		}

		const EMovementMode PreviousMovementMode = MovementComponent->MovementMode;
		MovementComponent->SetMovementMode(NewMovementMode);
		UE_LOG(LogTraversalComponent, Verbose,
		       TEXT("SetMovementMode: Character=%s Previous=%s New=%s"),
		       *GetNameSafe(Character),
		       *MovementModeToString(PreviousMovementMode),
		       *MovementModeToString(NewMovementMode.GetValue()));
	}
	else
	{
		UE_LOG(LogTraversalComponent, Warning,
		       TEXT("SetMovementMode: Owner is not a Character. Owner=%s RequestedMode=%s"),
		       *GetNameSafe(GetOwner()),
		       *MovementModeToString(NewMovementMode.GetValue()));
	}
}

void UTraversalComponent::SetReplicationBehavior(bool ClientAuthoritative)
{
	if(ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();
		if (!MovementComponent)
		{
			return;
		}

		MovementComponent->bClientIgnoreMovementCorrections = ClientAuthoritative;
		MovementComponent->bServerAcceptClientAuthoritativePosition = ClientAuthoritative;
	}
}

bool UTraversalComponent::TagCompare(const TArray<FName>& TheComponentTags, ETraversalActionType CheckForThis)
{
	for (const FName& Tag : TheComponentTags)
	{
		for (const auto& [BannedTag, BannedType]: BannedTags)
		{
			FString TagString = Tag.ToString();
			bool bIsStringEqual = BannedTag == TagString;
			bool bIsTypeEqual = (BannedType == ETraversalActionType::None) || (BannedType == CheckForThis);

			if (bIsStringEqual && bIsTypeEqual)
			{
				return true;
			}
		}
	}

	return false;
}

FTraversalCheckResult UTraversalComponent::GetTraversalResult() const
{
	return TraversalResult;
}
