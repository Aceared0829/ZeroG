// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UserWidget_ResourceBar.generated.h"

class UProgressBar;
/**
 * 
 */
UCLASS()
class ZEROG_API UUserWidget_ResourceBar : public UUserWidget
{
	GENERATED_BODY()
protected:
	void BindWidgetToBlood();
	virtual void NativeDestruct() override;
	TWeakObjectPtr<class UAttributeSet_PlayerState> BoundAttributes;
	virtual void NativeConstruct() override;
	
public:
	UPROPERTY(BlueprintReadOnly)
	AActor* AttachedActor;
	
	UFUNCTION(BlueprintCallable, Category = "ResourceBar")
	void InitializeAttachedActor(AActor* Actor);
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> BloodBar;
	
	UFUNCTION(BlueprintCallable)
	void UpdateBloodBar(const float& CurrentValue,const float& MaxValue);
};
