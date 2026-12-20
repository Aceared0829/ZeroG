// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#include "MotionMatchingInCpp/CommonGameplay/Player/AnimPlayerController.h"

#include "ZeroGController.generated.h"

class UAbilitySystemComponent;
class UUserWidget;
class UUserWidget_ResourceBar;
/**
 * 
 */
UCLASS()
class ZEROG_API AZeroGController : public AAnimPlayerController
{
	GENERATED_BODY()
	
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void OnRep_PlayerState() override;
	
public:
	virtual void SetPawn(APawn* InPawn) override;
	UAbilitySystemComponent* GetAbilitySystemComponent() const;
	void RefreshLocalHUD();

private:
	void ReleaseLocalHUD();

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSubclassOf<UUserWidget_ResourceBar> ResourceBarClass;

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSubclassOf<UUserWidget> ComboDebugClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget_ResourceBar> ResourceBar;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ComboDebug;

	TWeakObjectPtr<APlayerState> BoundState;
};
