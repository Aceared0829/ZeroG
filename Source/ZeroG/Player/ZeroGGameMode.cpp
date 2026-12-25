// Fill out your copyright notice in the Description page of Project Settings.


#include "ZeroGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

void AZeroGGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
#if WITH_EDITOR
	// Uncooked MainMap HLOD packages contain render-only actors stripped by -server.
	// Do not change rendering in clients or a shared PIE process.
	if (IsRunningDedicatedServer() && MapName == TEXT("MainMap"))
	{
		IConsoleManager::Get().ProcessUserConsoleInput(TEXT("wp.Runtime.HLOD 0"), *GLog, GetWorld());
	}
#endif
}

AActor* AZeroGGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	AActor* Default = Super::ChoosePlayerStart_Implementation(Player);
	const auto* DefaultStart = Cast<APlayerStart>(Default);
	const FName Primary(TEXT("ZeroG.Primary"));
	const FName Party(TEXT("ZeroG.Party"));
	if (!DefaultStart || (DefaultStart->PlayerStartTag != Primary && DefaultStart->PlayerStartTag != Party))
		return Default; // Other maps and Play From Here keep their authored behavior.

	UWorld* World = GetWorld();
	TSet<AActor*> Reserved;
	for (auto It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const auto* Other = It->Get();
		if (Other && Other != Player && Other->StartSpot.IsValid())
			Reserved.Add(Other->StartSpot.Get());
	}

	// A pawn may already have moved away, or may still be spawning. Geometry alone
	// cannot tell whether a late joiner would reuse another controller's start.
	UClass* PawnClass = GetDefaultPawnClassForController(Player);
	APawn* Template = PawnClass ? PawnClass->GetDefaultObject<APawn>() : nullptr;
	APlayerStart* Available = nullptr;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		APlayerStart* Spot = *It;
		if ((Spot->PlayerStartTag != Primary && Spot->PlayerStartTag != Party) || Reserved.Contains(Spot)) continue;
		if (World->EncroachingBlockingGeometry(Template, Spot->GetActorLocation(), Spot->GetActorRotation())) continue;
		if (Spot->PlayerStartTag == Primary) return Spot;
		Available = Spot;
	}
	return Available ? Available : Default;
}
