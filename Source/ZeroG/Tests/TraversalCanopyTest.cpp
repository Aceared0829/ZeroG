#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimMontage.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "UnrealClient.h"
#include "Components/CapsuleComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::CanopyTest
{
static void Run(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
		!FParse::Param(FCommandLine::Get(), TEXT("MainMapCanopy"))) return;
	FString Capture;
	FParse::Value(FCommandLine::Get(), TEXT("CanopyFrames="), Capture);
	FTSTicker::GetCoreTicker().AddTicker(TEXT("CanopyTest"), 0.f,
		[Game = MakeWeakObjectPtr(World), Capture, Index = 0, Frame = 0, Press = 0, End = 0, Started = false, Failed = false,
		 PeakZ = 0., PeakX = -1000., Reverse = 0.](float) mutable
	{
		if (!Game.IsValid()) return false;
		auto* PC = Game->GetFirstPlayerController();
		auto* Hero = PC ? Cast<AZeroGCharacter>(PC->GetPawn()) : nullptr;
		if (!Hero) return true;
		auto* Move = Hero->GetCharacterMovement();
		auto* Traversal = Hero->FindComponentByClass<UTraversalComponent>();
		// The two overlapping slabs above the opening are backed by a raised beam.
		// The last three negative controls land before reaching the lip.
		struct FTrial { double Distance; bool RunUp; bool Forward; bool ExpectClimb; };
		static constexpr FTrial Trials[] = {
			{65, false, false, true}, {40, false, false, true}, {90, false, false, true},
			{250, true, true, true}, {300, true, true, true}, {360, true, true, true}, {400, true, true, true},
			{140, false, true, false}, {195, false, true, false}, {440, true, true, false},
		};
		const auto& Trial = Trials[Index];
		const FVector Origin(280., -2488.3125, 0.);
		const FVector Axis(0,-1,0);
		const int32 Start = Index == 0 ? 120 : 40;
		const int32 Hold = FMath::RoundToInt(1.0 / FApp::GetDeltaTime());
		if (++Frame == 1)
		{
			Move->StopMovementImmediately();
			PC->SetControlRotation(FRotator(5,-90,0));
			Hero->SetActorLocationAndRotation(Origin - Axis * (Trial.RunUp ? 505. : Trial.Distance) + FVector(0,0,100), Axis.Rotation(),
				false, nullptr, ETeleportType::TeleportPhysics);
			Move->SetMovementMode(MOVE_Falling);
		}
		if (Trial.Forward && Frame >= Start && !Started) Hero->AddMovementInput(Axis, 1.f);
		if (!Press && Frame >= Start && (!Trial.RunUp || (Origin - Hero->GetActorLocation()).Dot(Axis) <= Trial.Distance)) Press = Frame;
		if (Press && (Frame == Press || Frame == Press + Hold))
			PC->InputKey(FInputKeyEventArgs(Game->GetGameViewport()->Viewport, FInputDeviceId::CreateFromInternalId(0),
				EKeys::SpaceBar, Frame == Press ? IE_Pressed : IE_Released, Frame == Press ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		const auto Pos = Hero->GetActorLocation();
		const double X = (Pos - Origin).Dot(Axis);
		if (Press)
		{
			PeakZ = FMath::Max(PeakZ, Pos.Z);
			PeakX = FMath::Max(PeakX, X);
			Reverse = FMath::Max(Reverse, PeakX - X);
			if (Traversal && Traversal->bIsDoingTraversalAction && !Started)
			{
				Started = true;
				const auto& R = Traversal->TraversalResult;
				Failed |= R.ActionType != ETraversalActionType::Mantle || R.FrontLedgeLocation.Z < 235. ||
					R.ObstacleDepth < 2. * Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
				UE_LOG(LogTemp, Display, TEXT("CANOPY %d started frame=%d X=%.1f Z=%.1f top=%.1f h=%.1f depth=%.1f %s t=%.3f"),
					Index, Frame-Press, X, Pos.Z, R.FrontLedgeLocation.Z, R.ObstacleHeight, R.ObstacleDepth, *GetNameSafe(R.ChosenMontage), R.StartTime);
			}
		}
		if (Started && !Traversal->bIsDoingTraversalAction && !End) End = Frame;
		if (Index == 0 && !Capture.IsEmpty() && Frame >= Start - 25 && Frame % 3 == 0)
			FScreenshotRequest::RequestScreenshot(Capture / FString::Printf(TEXT("ledge_%04d.png"), Frame), false, false);
		if (!Press && Frame > Start + Hold * 3)
		{
			UE_LOG(LogTemp, Error, TEXT("CANOPY approach timeout"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		if (!Press || Frame < Press + Hold + 25 || (Started && Frame < Press + Hold * 5 && (!End || Frame < End + 25))) return true;
		const bool Top = X > 0 && Pos.Z > 320 && Move->IsMovingOnGround();
		UE_LOG(LogTemp, Display, TEXT("CANOPY %d dist=%.1f peak=%.1f X=%.1f Z=%.1f reverse=%.1f top=%d"),
			Index, Trial.Distance, PeakZ, X, Pos.Z, Reverse, Top);
		Failed |= !Traversal || Started != Trial.ExpectClimb || Top != Trial.ExpectClimb ||
			Traversal->bIsDoingTraversalAction || !Move->IsMovingOnGround() || Reverse > 12. || PeakZ < 150.;
		if (++Index == UE_ARRAY_COUNT(Trials))
		{
			UE_LOG(LogTemp, Display, TEXT("CANOPY %s"), Failed ? TEXT("FAIL") : TEXT("PASS"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		Started = false;
		Frame = Press = End = 0;
		PeakZ = Reverse = 0;
		PeakX = -1000;
		return true;
	});
}
static FAutoConsoleCommandWithWorld Command(TEXT("ZeroG.TestCanopy"), TEXT("MainMap canopy regression"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
