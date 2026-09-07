// Fill out your copyright notice in the Description page of Project Settings.


#include "UserWidget_ComboCompDebug.h"

#include "Components/TextBlock.h"

#include "GameFramework/Pawn.h"

#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

void UUserWidget_ComboCompDebug::NativeConstruct()
{
	Super::NativeConstruct();
	TryResolveComboComponent();
	InitializeTextBaseOnConstruct();
}

void UUserWidget_ComboCompDebug::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateKongFuCountNumberByTick();
}

void UUserWidget_ComboCompDebug::InitializeTextBaseOnConstruct()
{
	if (!AreTextBlocksBound())
	{
		if (!bHasLoggedMissingBinding)
		{
			bHasLoggedMissingBinding = true;
			UE_LOG(LogTemp, Warning, TEXT("UUserWidget_ComboCompDebug: One or more TextBlocks are not bound."));
		}
		return;
	}

	TextBlock_LightAttackCount->SetText(FText::FromString(TEXT("轻攻击段数:")));
	TextBlock_LightAttackNumber->SetText(FText::FromString(TEXT("0")));
	
	TextBlock_SpecialAttackCount->SetText(FText::FromString(TEXT("切手击段数:")));
	TextBlock_SpecialAttackNumber->SetText(FText::FromString(TEXT("0")));
	
	TextBlock_KongFuAttackCount->SetText(FText::FromString(TEXT("武学击段数:")));
	TextBlock_KongFuAttackNumber->SetText(FText::FromString(TEXT("0")));
}

void UUserWidget_ComboCompDebug::UpdateKongFuCountNumberByTick()
{
	if (!AreTextBlocksBound())
	{
		if (!bHasLoggedMissingBinding)
		{
			bHasLoggedMissingBinding = true;
			UE_LOG(LogTemp, Warning, TEXT("UUserWidget_ComboCompDebug: One or more TextBlocks are not bound."));
		}
		return;
	}

	if (!ComboCompRef.IsValid() && !TryResolveComboComponent())
	{
		return;
	}

	if (ComboCompRef.IsValid())
	{
		TextBlock_LightAttackNumber->SetText(
			FText::FromString(FString::Printf(TEXT("%d"), ComboCompRef.Get()->LightAttackCount)));
		TextBlock_SpecialAttackNumber->SetText(
			FText::FromString(FString::Printf(TEXT("%d"), ComboCompRef.Get()->SpecialAttackCount)));
		TextBlock_KongFuAttackNumber->SetText(
			FText::FromString(FString::Printf(TEXT("%d"), ComboCompRef.Get()->KongFuAttackCount)));
	}
	else if (!bHasLoggedMissingAttackSystem)
	{
		bHasLoggedMissingAttackSystem = true;
		UE_LOG(LogTemp, Warning, TEXT("UUserWidget_ComboCompDebug: Combo component is unavailable."));
	}
}

bool UUserWidget_ComboCompDebug::TryResolveComboComponent()
{
	APawn* PlayerPawn = GetOwningPlayerPawn();
	if (!PlayerPawn || !PlayerPawn->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		if (!bHasLoggedMissingAttackSystem)
		{
			bHasLoggedMissingAttackSystem = true;
			UE_LOG(LogTemp, Warning, TEXT("UUserWidget_ComboCompDebug: PlayerPawn is null or does not implement IAttackSystemInterface."));
		}
		ComboCompRef = nullptr;
		return false;
	}

	ComboCompRef = IAttackSystemInterface::Execute_GetComboComponent(PlayerPawn);
	if (!ComboCompRef.IsValid())
	{
		if (!bHasLoggedMissingAttackSystem)
		{
			bHasLoggedMissingAttackSystem = true;
			UE_LOG(LogTemp, Warning, TEXT("UUserWidget_ComboCompDebug: IAttackSystemInterface returned null combo component."));
		}
		return false;
	}

	bHasLoggedMissingAttackSystem = false;
	return true;
}

bool UUserWidget_ComboCompDebug::AreTextBlocksBound() const
{
	return TextBlock_LightAttackCount
		&& TextBlock_LightAttackNumber
		&& TextBlock_SpecialAttackCount
		&& TextBlock_SpecialAttackNumber
		&& TextBlock_KongFuAttackCount
		&& TextBlock_KongFuAttackNumber;
}
