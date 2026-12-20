#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::TraversalNetworkTest
{
static AStaticMeshActor* SpawnBlock(UWorld* World, FVector Location, FVector Scale)
{
	auto* Block = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
	auto* Mesh = Block->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetIsReplicated(true);
	Block->SetActorScale3D(Scale);
	Block->SetReplicates(true);
	Block->SetReplicateMovement(true);
	return Block;
}

static void Run()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("TraversalNetTest")) || !IsRunningGame()) return;
	FTSTicker::GetCoreTicker().AddTicker(TEXT("TraversalNetTest"), .02f,
		[Started = 0., Seen = false, Setup = false, Sent = false, Finished = 0.,
		 Obstacle = TWeakObjectPtr<AStaticMeshActor>(), Predicted = false, Rejected = false](float) mutable
	{
		UWorld* Game = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game) Game = Context.World();
		}
		if (!Game || !Game->HasBegunPlay() || Game->GetNetMode() == NM_Standalone) return true;
		const bool Server = Game->GetNetMode() == NM_ListenServer;
		const bool Observer = FParse::Param(FCommandLine::Get(), TEXT("TraversalObserver"));
		const double Now = Game->GetTimeSeconds();
		if (Server && !Setup)
		{
			if (Game->GetNumPlayerControllers() < 3) return true;
			SpawnBlock(Game, FVector(0,0,4950), FVector(10,10,1));
			Obstacle = SpawnBlock(Game, FVector(90,0,5042.5), FVector(.5,4,.85));
			// Actor tags are local to the server. The first request must be rejected, then retried.
			Obstacle->Tags.Add(TEXT("CantTraversal"));
			int32 Remote = 0;
			for (auto It = Game->GetPlayerControllerIterator(); It; ++It)
			{
				auto* PC = It->Get();
				if (!PC || PC->IsLocalController()) continue;
				const FVector Spawn(0, Remote++ * 350, 5100);
				if (!PC->GetPawn()) Game->GetAuthGameMode()->RestartPlayerAtTransform(PC, FTransform(Spawn));
				auto* Pawn = Cast<AZeroGCharacter>(PC->GetPawn());
				if (!Pawn) continue;
				Pawn->GetCharacterMovement()->StopMovementImmediately();
				PC->SetControlRotation(FRotator::ZeroRotator);
				Pawn->TeleportTo(Spawn, FRotator::ZeroRotator);
			}
			UE_LOG(LogTemp, Display, TEXT("TRNET setup remote=%d"), Remote);
			Setup = true;
		}
		for (TActorIterator<AZeroGCharacter> It(Game); It; ++It)
		{
			auto* Hero = *It;
			const FVector Pos = Hero->GetActorLocation();
			if (Pos.Z < 4900 || FMath::Abs(Pos.Y) > 200) continue;
			auto* Component = Hero->FindComponentByClass<UTraversalComponent>();
			if (!Component) continue;
			if (!Started)
			{
				Started = Now;
				UE_LOG(LogTemp, Display, TEXT("TRNET ready role=%d replicated=%d pos=%s"), int32(Hero->GetLocalRole()),
					Component->GetIsReplicated(), *Pos.ToString());
			}
			if (Server && Obstacle.IsValid() && Now - Started > 3.5)
			{
				Obstacle->Tags.Remove(TEXT("CantTraversal"));
				Obstacle.Reset();
			}
			if (!Server && !Observer && Hero->IsLocallyControlled() && Now - Started > 2 && !Sent)
			{
				Hero->GetController()->SetControlRotation(FRotator::ZeroRotator);
				Hero->SetActorRotation(FRotator::ZeroRotator);
				if (Predicted && !Rejected && !Component->bIsDoingTraversalAction && Now - Started < 3.5)
				{
					Rejected = !Hero->GetCharacterMovement()->IsFlying() &&
						!Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("Abilities.Traversal"))) &&
						Component->TraversalResult.ActionType == ETraversalActionType::None;
					if (Rejected) UE_LOG(LogTemp, Display, TEXT("TRNET rejection restored state"));
				}
				if (Predicted && (!Rejected || Now - Started < 5.)) continue;
				const auto Status = Component->TryStartTraversal(Component->BuildTraversalCheckInputs());
				UE_LOG(LogTemp, Display, TEXT("TRNET request status=%d pos=%s"), int32(Status), *Pos.ToString());
				if (!Predicted)
				{
					Predicted = Status == ETraversalAttempt::Started;
					continue;
				}
				Sent = true;
			}
			if ((Server || Observer || Sent) && Component->bIsDoingTraversalAction && !Seen)
			{
				Seen = true;
				UE_LOG(LogTemp, Display, TEXT("TRNET active role=%d action=%d"), int32(Hero->GetLocalRole()), int32(Component->TraversalResult.ActionType));
			}
			if (Seen && !Component->bIsDoingTraversalAction && !Finished)
			{
				Finished = Now;
				const bool Success = Pos.X > 150 && Component->TraversalResult.ActionType == ETraversalActionType::Hurdle &&
					!Hero->GetCharacterMovement()->IsFlying();
				UE_LOG(LogTemp, Display, TEXT("TRNET %s pos=%s"), Success ? TEXT("PASS") : TEXT("FAIL"), *Pos.ToString());
			}
		}
		if ((Finished && Now - Finished > (Server ? 4. : 2.)) || (Started && Now - Started > 12.))
		{
			FPlatformMisc::RequestExit(false);
			return false;
		}
		return true;
	});
}
static FAutoConsoleCommand Command(TEXT("ZeroG.TestTraversalNetwork"), TEXT("Loopback traversal regression"),
	FConsoleCommandDelegate::CreateStatic(&Run));
}
#endif
