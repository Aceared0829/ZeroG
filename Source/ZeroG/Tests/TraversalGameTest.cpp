#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "MotionWarpingComponent.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::TraversalTest
{
struct FScenario
{
	const TCHAR* Name;
	double Depth;
	double Height;
	bool bDrop;
	const TCHAR* Action;
	bool bCatch = false;
};

static constexpr FScenario Cases[] = {
	{TEXT("Flat"), 0, 0, false, TEXT("")},
	{TEXT("Rail"), 50, 85, false, TEXT("Hurdle")},
	{TEXT("Drop"), 50, 85, true, TEXT("Vault")},
	{TEXT("Platform"), 400, 115, false, TEXT("Mantle")},
	{TEXT("Forbidden"), 50, 85, false, TEXT("")},
	{TEXT("AirCatch"), 400, 150, false, TEXT("Catch_Cliff"), true},
};

static UStaticMeshComponent* SpawnBox(UWorld* World, FVector Location, FVector Size)
{
	AActor* Box = World->SpawnActor<AActor>();
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Box);
	Box->SetRootComponent(Mesh);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetWorldLocation(Location);
	Mesh->SetWorldScale3D(Size / 100.0);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->RegisterComponent();
	return Mesh;
}

// Standalone game only. Each trial gets its own lane above MainMap, with no saved level changes.
static void Run(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
		!FParse::Param(FCommandLine::Get(), TEXT("TraversalTest"))) return;

	FTSTicker::GetCoreTicker().AddTicker(TEXT("TraversalGameTest"), 0.f,
		[WeakWorld = MakeWeakObjectPtr(World), Frame = 0, Index = 0, Failed = false,
		 Started = false, Jumped = false, Waiting = 0](float) mutable
	{
		UWorld* Game = WeakWorld.Get();
		if (!Game) return false;
		APlayerController* PC = Game->GetFirstPlayerController();
		auto* Hero = PC ? Cast<AZeroGCharacter>(PC->GetPawn()) : nullptr;
		if (!Hero || !Hero->GetAbilitySystemComponent())
		{
			if (++Waiting < 600) return true;
			UE_LOG(LogTemp, Error, TEXT("TRTEST missing player"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		if (Frame == 0)
		{
			TInlineComponentArray<UTraversalComponent*> Components(Hero);
			if (Components.Num() != 1 || Components[0] != Hero->TraversalComp ||
				Components[0]->CreationMethod != EComponentCreationMethod::Native || !Components[0]->GetIsReplicated())
			{
				UE_LOG(LogTemp, Error, TEXT("TRTEST expected one replicated native traversal component"));
				Failed = true;
			}
		}
		const FScenario& Trial = Cases[Index];
		const FVector Origin(0, Index * 1000., 5000.);
		auto* Movement = Hero->GetCharacterMovement();
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Abilities.Traversal"));
		const bool Active = Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
		if (++Frame == 1)
		{
			SpawnBox(Game, Origin + FVector(-440, 0, -50), FVector(1000, 600, 100));
			if (!Trial.bDrop) SpawnBox(Game, Origin + FVector(560, 0, -50), FVector(1000, 600, 100));
			if (Trial.Depth > 0 && !Trial.bCatch)
			{
				auto* Wall = SpawnBox(Game, Origin + FVector(65 + Trial.Depth / 2, 0, Trial.Height / 2),
					FVector(Trial.Depth, 400, Trial.Height));
				if (!*Trial.Action) Wall->GetOwner()->Tags.Add(TEXT("CantTraversal"));
			}
			Movement->StopMovementImmediately();
			PC->SetControlRotation(FRotator::ZeroRotator);
			Hero->SetActorLocationAndRotation(Origin + FVector(0, 0, 95), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			Movement->SetMovementMode(MOVE_Falling);
		}
		const bool ProbeOnly = FParse::Param(FCommandLine::Get(), TEXT("TraversalProbe"));
		if (Frame == 55 && Index == 1)
		{
			auto* Component = Hero->FindComponentByClass<UTraversalComponent>();
			auto* ASC = Hero->GetAbilitySystemComponent();
			for (const TCHAR* Name : {TEXT("Combo.Attack.KongFuAttack"), TEXT("Combo.Attack.SwitchWeaponAttack"), TEXT("Combo.Dodge.Common")})
			{
				const FGameplayTag Blocker = FGameplayTag::RequestGameplayTag(Name);
				ASC->AddLooseGameplayTag(Blocker);
				FTraversalCheckResult Result;
				Failed |= !Component || Component->EvaluateTraversal(Component->BuildTraversalCheckInputs(), Result) != ETraversalAttempt::Blocked;
				ASC->RemoveLooseGameplayTag(Blocker);
			}
		}
		if (Trial.bCatch && Frame == 64)
		{
			// The obstacle only becomes reachable after take-off. A Started-only binding misses it.
			Failed |= !Movement->IsFalling() || !Jumped;
			SpawnBox(Game, Origin + FVector(65 + Trial.Depth / 2, 0, Trial.Height / 2),
				FVector(Trial.Depth, 400, Trial.Height));
		}
		if (ProbeOnly && Frame == 60)
		{
			auto* Component = Hero->FindComponentByClass<UTraversalComponent>();
			FTraversalCheckResult Candidate;
			const auto Result = Component ? Component->EvaluateTraversal(Component->BuildTraversalCheckInputs(), Candidate)
				: ETraversalAttempt::InvalidOwner;
			const FString Montage = GetNameSafe(Candidate.ChosenMontage);
			UE_LOG(LogTemp, Display, TEXT("TRTEST probe %s status=%d montage=%s start=%.3f height=%.1f depth=%.1f"),
				Trial.Name, int32(Result), *Montage, Candidate.StartTime, Candidate.ObstacleHeight, Candidate.ObstacleDepth);
			Failed |= *Trial.Action ? Result != ETraversalAttempt::Ready || !Montage.Contains(Trial.Action)
				: Result != (Trial.Depth > 0 ? ETraversalAttempt::Banned : ETraversalAttempt::NoObstacle);
		}
		const bool Direct = FParse::Param(FCommandLine::Get(), TEXT("TraversalDirect"));
		if (Direct && !ProbeOnly && Frame == 60)
		{
			auto* Component = Hero->FindComponentByClass<UTraversalComponent>();
			if (!Component)
			{
				Failed = true;
				return true;
			}
			const auto Inputs = Component->BuildTraversalCheckInputs();
			if (Index == 1)
			{
				auto* Warp = Hero->FindComponentByClass<UMotionWarpingComponent>();
				auto* Capsule = Hero->GetCapsuleComponent();
				const auto Clean = [&]()
				{
					return !Component->bIsDoingTraversalAction && !Movement->IsFlying() &&
						!Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag) &&
						Warp && !Warp->FindWarpTarget(TEXT("FrontLedge")) && !Warp->FindWarpTarget(TEXT("BackFloor")) &&
						!Warp->FindWarpTarget(TEXT("BackLedge"));
				};
				Failed |= Component->TryStartTraversal(Inputs) != ETraversalAttempt::Started;
				auto* Hit = Component->TraversalResult.HitComponent.Get();
				Failed |= !Hit || !Capsule->GetMoveIgnoreComponents().Contains(Hit);
				Failed |= Component->TryStartTraversal(Inputs) != ETraversalAttempt::Busy;
				Component->CancelTraversal();
				Failed |= !Clean() || Capsule->GetMoveIgnoreComponents().Contains(Hit);
				if (Hit)
				{
					Capsule->IgnoreComponentWhenMoving(Hit, true);
					Failed |= Component->TryStartTraversal(Inputs) != ETraversalAttempt::Started;
					Hero->GetMesh()->GetAnimInstance()->Montage_Stop(0.f);
					Failed |= !Clean() || !Capsule->GetMoveIgnoreComponents().Contains(Hit);
					Capsule->IgnoreComponentWhenMoving(Hit, false);
				}
				UE_LOG(LogTemp, Display, TEXT("TRTEST cancel/interrupt/restart failed=%d"), Failed);
			}
			if (Component->TryStartTraversal(Inputs) != ETraversalAttempt::Started) Hero->Jump();
		}
		if (!Direct && !ProbeOnly && (Frame == 60 || Frame == 70))
		{
			PC->InputKey(FInputKeyEventArgs(Game->GetGameViewport()->Viewport, FInputDeviceId::CreateFromInternalId(0),
				EKeys::SpaceBar, Frame == 60 ? IE_Pressed : IE_Released, Frame == 60 ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		}
		if (Frame > 60 && Active && !Started)
		{
			Started = true;
			const auto* Native = Hero->FindComponentByClass<UTraversalComponent>();
			Failed |= !Native || !Native->bIsDoingTraversalAction;
			const FString Montage = GetNameSafe(Hero->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage());
			Failed |= !Montage.Contains(Trial.Action);
			UE_LOG(LogTemp, Display, TEXT("TRTEST %s frame=%d montage=%s"), Trial.Name, Frame,
				*Montage);
		}
		if (Frame > 60 && Movement->IsFalling() && Movement->Velocity.Z > 150) Jumped = true;
		if (Frame < (ProbeOnly ? 62 : (Trial.bCatch ? 420 : 220))) return true;
		const bool ExpectJump = !*Trial.Action;
		Failed |= Active || Movement->IsFlying() || (ProbeOnly ? Started : (ExpectJump ? !Jumped || Started : !Started));
		const FVector End = Hero->GetActorLocation() - Origin;
		if (!ProbeOnly && !ExpectJump)
		{
			Failed |= End.X < 100 || (Trial.bDrop ? !Movement->IsFalling() : !Movement->IsMovingOnGround());
			if (Trial.Depth > 200) Failed |= End.Z < Trial.Height + 70;
		}
		UE_LOG(LogTemp, Display, TEXT("TRTEST %s started=%d jump=%d active=%d mode=%d position=%s"),
			Trial.Name, Started, Jumped, Active, int32(Movement->MovementMode), *(Hero->GetActorLocation() - Origin).ToString());
		if (++Index < UE_ARRAY_COUNT(Cases) && !(Cases[Index].bCatch && (ProbeOnly || Direct)))
		{
			Frame = 0;
			Jumped = Started = false;
			return true;
		}
		UE_LOG(LogTemp, Display, TEXT("TRTEST %s"), Failed ? TEXT("FAIL") : TEXT("PASS"));
		FPlatformMisc::RequestExit(false);
		return false;
	});
}

static FAutoConsoleCommandWithWorld Command(TEXT("ZeroG.TestTraversal"), TEXT("MainMap traversal input regression"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
