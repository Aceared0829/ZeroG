#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "UnrealClient.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::TraversalRender
{
static void Box(UWorld* World, FVector Center, FVector Size)
{
	auto* Actor = World->SpawnActor<AActor>();
	auto* Mesh = NewObject<UStaticMeshComponent>(Actor);
	Actor->SetRootComponent(Mesh);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetWorldLocation(Center);
	Mesh->SetWorldScale3D(Size / 100.);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->RegisterComponent();
}

static void Run(UWorld* World)
{
	FString Dir;
	if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
		!FParse::Value(FCommandLine::Get(), TEXT("TraversalFrames="), Dir)) return;
	const bool Rails = FParse::Param(FCommandLine::Get(), TEXT("MainMapRails"));
	int32 Weapon = 0;
	FParse::Value(FCommandLine::Get(), TEXT("TestWeapon="), Weapon);
	FTSTicker::GetCoreTicker().AddTicker(TEXT("TraversalRender"), 0.f,
		[Game = MakeWeakObjectPtr(World), Dir, Weapon, Rails, Camera = TWeakObjectPtr<ACameraActor>(),
		 Frame = 0, Index = 0, Press = 0, Began = 0, Ended = 0, Failed = false](float) mutable
	{
		if (!Game.IsValid()) return false;
		auto* PC = Game->GetFirstPlayerController();
		auto* Hero = PC ? Cast<AZeroGCharacter>(PC->GetPawn()) : nullptr;
		if (!Hero || !Hero->WeaponComp->SecondWeapon) return true;
		auto* Move = Hero->GetCharacterMovement();
		auto* Traversal = Hero->FindComponentByClass<UTraversalComponent>();
		if (!Traversal) return false;
		const int32 Kind = Rails ? 0 : Index % 3;
		const int32 Speed = Rails ? 1 + (Index / 4) : Index / 3;
		// Real MainMap rails. Face Cube4 toward -Y and Cube3 toward +Y.
		const int32 Lane = Index % 4;
		const double Sign = Lane >= 2 ? 1. : -1.;
		const FVector Axis = Rails ? FVector(0, Sign, 0) : FVector::ForwardVector;
		const auto ToLane = [Rails, Sign](const FVector& Delta)
		{
			return Rails ? FVector(Sign * Delta.Y, Delta.X, Delta.Z) : Delta;
		};
		const FVector Rail = Lane >= 2 ? FVector(280, -1352.5, 0) : FVector(280, -1917.5, 0);
		const FVector Origin = Rails ? Rail : FVector(0, Index * 1500., 5000.);
		const double Depth = Kind == 2 ? 500. : 50.;
		const double Height = Kind == 2 ? 120. : 85.;
		const double RunUp = Rails ? 505. : Speed == 0 ? 200. : Speed == 1 ? 390. : 810.;
		const double RailReach[] = {210., 390., 390., 418.};
		const double Reach = Rails ? RailReach[Lane] : (Speed == 0 ? 115. : Speed == 1 ? 205. : 250.);
		if (++Frame == 1)
		{
			if (Index == 0)
			{
				if (!Rails)
				{
					Camera = Game->SpawnActor<ACameraActor>();
					Camera->GetCameraComponent()->SetFieldOfView(64.f);
					PC->SetViewTarget(Camera.Get());
				}
				if (Weapon) Hero->WeaponComp->EquipWeaponToHand(Weapon == 1);
			}
			if (!Rails)
			{
				Box(Game.Get(), Origin + FVector(-500,0,-50), FVector(1000,850,100));
				Box(Game.Get(), Origin + FVector(Depth/2,0,Height/2), FVector(Depth,330,Height));
				Box(Game.Get(), Origin + FVector(800,0,Kind == 1 ? -250 : -50), FVector(1600,850,100));
			}
			Move->StopMovementImmediately();
			PC->SetControlRotation(FRotator(Rails ? -18. : 0., Axis.Rotation().Yaw, 0.));
			Hero->SetActorLocationAndRotation(Origin - Axis * RunUp + FVector(0,0,Rails ? 100 : 96), Axis.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
			Move->SetMovementMode(MOVE_Falling);
			Hero->CharacterInputState.bWantsToWalk = Speed == 0;
			Hero->CharacterInputState.bWantsToSprint = Speed == 2;
		}
		const FVector Rel = ToLane(Hero->GetActorLocation() - Origin);
		if (Camera.IsValid())
		{
			const FVector Focus = Origin + FVector(Rel.X + 36, 0, Rel.Z + 12);
			const FVector Offset(-135, -485, 110);
			Camera->SetActorLocationAndRotation(Focus + Offset, (-Offset).Rotation());
		}
		const int32 Start = Index ? 35 : 160;
		if (Frame >= Start && (!Ended || Frame < Ended + 22))
			Hero->AddMovementInput(Axis, 1.f);
		if (!Press && Rel.X >= -Reach)
		{
			Press = Frame;
			UE_LOG(LogTemp, Display, TEXT("TRVIS %d press frame=%d gait=%d speed=%.1f x=%.1f weapon=%s"), Index, Frame,
				int32(Hero->Gait), Move->Velocity.Size2D(), Rel.X, *GetNameSafe(Hero->WeaponComp->CurrentWeapon));
			Failed |= int32(Hero->Gait) != Speed || (!Rails && Speed == 2 && Move->Velocity.Size2D() < 600);
			Failed |= Weapon && Hero->WeaponComp->CurrentWeapon != (Weapon == 1 ? Hero->WeaponComp->FirstWeapon : Hero->WeaponComp->SecondWeapon);
		}
		// Keep the button down through landing for catches. Release after one second
		// even if the probe misses, so the next trial starts with a fresh input.
		const int32 Hold = Rails && Lane != 0 ? FMath::RoundToInt(1. / FApp::GetDeltaTime()) : 8;
		if (Press && (Frame == Press || Frame == Press + Hold))
		{
			PC->InputKey(FInputKeyEventArgs(Game->GetGameViewport()->Viewport, FInputDeviceId::CreateFromInternalId(0),
				EKeys::SpaceBar, Frame == Press ? IE_Pressed : IE_Released, Frame == Press ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		}
		if (Traversal->bIsDoingTraversalAction && !Began)
		{
			Began = Frame;
			const auto& Result = Traversal->TraversalResult;
			UE_LOG(LogTemp, Display, TEXT("TRVIS %d begin frame=%d montage=%s start=%.3f"), Index, Frame, *GetNameSafe(Result.ChosenMontage), Result.StartTime);
			const ETraversalActionType Expected[] = {ETraversalActionType::Hurdle, ETraversalActionType::Vault, ETraversalActionType::Mantle};
			Failed |= Result.ActionType != Expected[Kind];
		}
		if (Began && !Traversal->bIsDoingTraversalAction && !Ended)
		{
			Ended = Frame;
			UE_LOG(LogTemp, Display, TEXT("TRVIS %d end frame=%d pos=%s"), Index, Frame, *Rel.ToString());
		}
		if (Weapon && Began && (Frame == Began + 10 || (Ended && Frame == Ended + 12)))
		{
			AWeapon* Blade = Hero->WeaponComp->CurrentWeapon.Get();
			const bool CorrectGrip = Blade && Blade == (Weapon == 1 ? Hero->WeaponComp->FirstWeapon : Hero->WeaponComp->SecondWeapon) &&
				Blade->GetAttachParentSocketName() == (Ended ? Blade->EquipAttachSocketName : Blade->UnEquipAttachSocketName) &&
				Blade->GetRootComponent()->GetRelativeTransform().Equals(FTransform::Identity, .01f);
			Failed |= !CorrectGrip;
			UE_LOG(LogTemp, Display, TEXT("TRVIS %d grip stowed=%d valid=%d"), Index, !Ended, CorrectGrip);
		}
		if (Rails && Press)
		{
			const FVector Pelvis = ToLane(Hero->GetRetargetedMesh()->GetSocketLocation(TEXT("pelvis")) - Origin);
			const FVector View = ToLane(PC->PlayerCameraManager->GetCameraLocation() - Origin);
			UE_LOG(LogTemp, Log, TEXT("TRRAIL %d %d %.2f %.2f %.2f %.2f %.2f %.2f %.3f"),
				Index, Frame, Rel.X, Rel.Z, Pelvis.X, Pelvis.Z, View.X, View.Z, Move->Velocity.Dot(Axis));
		}
		if (!Rails && Press && Frame % 3 == 0)
		{
			const FVector Pelvis = Hero->GetRetargetedMesh()->GetSocketLocation(TEXT("pelvis")) - Origin;
			UE_LOG(LogTemp, Log, TEXT("TRPOSE %d %d %.2f %.2f %.2f %.2f"), Index, Frame, Rel.X, Rel.Z, Pelvis.X, Pelvis.Z);
		}
		if (FApp::CanEverRender() && Frame >= Start && Frame % 3 == 0 && (!Rails || Lane == 1 || Lane == 2))
		{
			FScreenshotRequest::RequestScreenshot(Dir / FString::Printf(TEXT("%02d_%04d.png"), Index, Frame), false, false);
		}
		const int32 Limit = Rails ? FMath::RoundToInt(5. / FApp::GetDeltaTime()) : 290;
		if ((!Ended || Frame < Ended + 48) && Frame < Start + Limit && (!Press || Began || Frame < Press + (Rails ? Limit : 80))) return true;
		const bool Landed = Ended && Move->IsMovingOnGround() && Rel.X > 40.;
		Failed |= !Landed;
		UE_LOG(LogTemp, Display, TEXT("TRVIS %d landed=%d pos=%s"), Index, Landed, *Rel.ToString());
		if (++Index == (Rails ? 8 : 9))
		{
			UE_LOG(LogTemp, Display, TEXT("TRVIS %s"), Failed ? TEXT("FAIL") : TEXT("PASS"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		Frame = Press = Began = Ended = 0;
		return true;
	});
}
static FAutoConsoleCommandWithWorld Command(TEXT("ZeroG.TestTraversalRender"), TEXT("Rendered traversal gait matrix"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
