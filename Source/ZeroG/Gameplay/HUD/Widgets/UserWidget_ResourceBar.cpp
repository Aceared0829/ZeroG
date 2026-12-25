// Fill out your copyright notice in the Description page of Project Settings.


#include "UserWidget_ResourceBar.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"

#include "Components/ProgressBar.h"

#include "GameFramework/Pawn.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"


void UUserWidget_ResourceBar::NativeConstruct()
{
	Super::NativeConstruct();
	
	if (IsValid(BloodBar))
	{
		BloodBar->SetPercent(1.0f);
	}
	
}

void UUserWidget_ResourceBar::NativeDestruct()
{
	if (BoundAttributes.IsValid())
		BoundAttributes->OnHealthChanged.RemoveDynamic(this, &UUserWidget_ResourceBar::UpdateBloodBar);
	BoundAttributes.Reset();
	Super::NativeDestruct();
}

void UUserWidget_ResourceBar::InitializeAttachedActor(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::InitializeAttachedActor - Actor is invalid"));
		return;
	}
	AttachedActor = Actor;
	
	BindWidgetToBlood();
}


void UUserWidget_ResourceBar::BindWidgetToBlood()
{
	if (!IsValid(AttachedActor))
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::BindWidgetToBlood - AttachedActor is invalid"));
		return;
	}
	const AActor* Owner = AttachedActor;
	if (!IsValid(Owner))
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::BindWidgetToBlood - Owner is invalid"));
		return;
	}
	IAbilitySystemInterface* AbilitySystemInterface = const_cast<IAbilitySystemInterface*>(Cast<IAbilitySystemInterface>(Owner));
	if (!AbilitySystemInterface)
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::BindWidgetToBlood - Owner does not implement IAbilitySystemInterface"));
		return;
	}
	const UAbilitySystemComponent* ASC = AbilitySystemInterface->GetAbilitySystemComponent();
	if (!IsValid(ASC))
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::BindWidgetToBlood - ASC is invalid"));
		return;
	}
	UAttributeSet_PlayerState* AttributeSet = const_cast<UAttributeSet_PlayerState*>(ASC->GetSet<UAttributeSet_PlayerState>());
	if (!IsValid(AttributeSet))
	{
		UE_LOG(LogTemp,Warning, TEXT("UUserWidget_ResourceBar::BindWidgetToBlood - AttributeSet is invalid"));
		return;
	}
	if (BoundAttributes.IsValid() && BoundAttributes != AttributeSet)
		BoundAttributes->OnHealthChanged.RemoveDynamic(this, &UUserWidget_ResourceBar::UpdateBloodBar);
	BoundAttributes = AttributeSet;
	AttributeSet->OnHealthChanged.AddUniqueDynamic(this, &UUserWidget_ResourceBar::UpdateBloodBar);
	UpdateBloodBar(AttributeSet->GetCurrentHealth(), AttributeSet->GetMaxHealth());
}

void UUserWidget_ResourceBar::UpdateBloodBar(const float& CurrentValue, const float& MaxValue)
{
	const float Percent = MaxValue > 0 ? CurrentValue / MaxValue : 0.0f;
	if (BloodBar) BloodBar->SetPercent(Percent);
}
