// Fill out your copyright notice in the Description page of Project Settings.


#include "ZeroGController.h"

#include "AbilitySystemComponent.h"
#include "ZeroGPlayerState.h"
#include "ZeroG/Gameplay/HUD/Widgets/UserWidget_ResourceBar.h"

void AZeroGController::BeginPlay()
{
	Super::BeginPlay();
	RefreshLocalHUD();
}

void AZeroGController::SetPawn(APawn* InPawn)
{
	if (InPawn != GetPawn()) ReleaseLocalHUD();
	Super::SetPawn(InPawn);
	RefreshLocalHUD();
}

void AZeroGController::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseLocalHUD();
	Super::EndPlay(Reason);
}

void AZeroGController::ReleaseLocalHUD()
{
	if (ResourceBar) ResourceBar->RemoveFromParent();
	if (ComboDebug) ComboDebug->RemoveFromParent();
	ResourceBar = nullptr;
	ComboDebug = nullptr;
	BoundState.Reset();
}

void AZeroGController::RefreshLocalHUD()
{
	// Pawn, controller and PlayerState can replicate in any order.
	if ((!HasActorBegunPlay() && !IsActorBeginningPlay()) || !IsLocalPlayerController() || !GetLocalPlayer()) return;
	APawn* Pawn = GetPawn();
	auto* PS = GetPlayerState<AZeroGPlayerState>();
	if (!IsValid(Pawn) || !IsValid(PS) || Pawn->GetPlayerState() != PS || !PS->AbilitySystemComponent)
	{
		ReleaseLocalHUD();
		return;
	}
	if (BoundState != PS || (ResourceBar && ResourceBar->AttachedActor != Pawn))
	{
		ReleaseLocalHUD();
		BoundState = PS;
	}
	if (!ResourceBar && ResourceBarClass)
	{
		ResourceBar = CreateWidget<UUserWidget_ResourceBar>(this, ResourceBarClass);
		if (ResourceBar)
		{
			ResourceBar->AddToPlayerScreen();
			ResourceBar->InitializeAttachedActor(Pawn);
		}
	}
	if (!ComboDebug && ComboDebugClass)
	{
		ComboDebug = CreateWidget<UUserWidget>(this, ComboDebugClass);
		if (ComboDebug) ComboDebug->AddToPlayerScreen();
	}
}

void AZeroGController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	if (PS)
	{
		UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		if (ASC)
		{
			ASC->RefreshAbilityActorInfo();
		}
	}
	RefreshLocalHUD();
}

UAbilitySystemComponent* AZeroGController::GetAbilitySystemComponent() const
{
	AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	return PS?PS->GetAbilitySystemComponent():nullptr;
}
