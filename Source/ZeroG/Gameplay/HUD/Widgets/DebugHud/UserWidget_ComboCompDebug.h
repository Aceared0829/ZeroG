// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UserWidget_ComboCompDebug.generated.h"

class UComboComponent;
class UTextBlock;
/**
 * 连击组件调试面板：用于显示攻击段数与各攻击类型是否可连续。
 */
UCLASS()
class ZEROG_API UUserWidget_ComboCompDebug : public UUserWidget
{
	GENERATED_BODY()
	
private:
	UPROPERTY()
	TWeakObjectPtr<UComboComponent> ComboCompRef;

protected:
	virtual void NativeConstruct() override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_LightAttackCount;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_LightAttackNumber;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_SpecialAttackCount;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_SpecialAttackNumber;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_KongFuAttackCount;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> TextBlock_KongFuAttackNumber;

private:
	UFUNCTION()
	void InitializeTextBaseOnConstruct();
	
	UFUNCTION()
	void UpdateKongFuCountNumberByTick();

	bool TryResolveComboComponent();
	bool AreTextBlocksBound() const;

	FIntVector DisplayedCounts = FIntVector::ZeroValue;
	bool bHasLoggedMissingAttackSystem = false;
	bool bHasLoggedMissingBinding = false;
};
