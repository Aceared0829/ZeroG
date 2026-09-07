// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"

#include "GameFramework/Actor.h"

#include "ZeroG/Gameplay/Data/DataAsset_AttributeSet_PlayerState.h"

#include "TestDamageActor.generated.h"

class UAttributeSet_PlayerState;

UCLASS()
class ZEROG_API ATestDamageActor : public AActor,public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ATestDamageActor();

	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Category="GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Category="GAS")
	TObjectPtr<UAttributeSet_PlayerState> AttributeSet_ZeroGPlayer;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Abilities|Attribute", meta=(AllowPrivateAccess=true))
	TObjectPtr<UDataAsset_AttributeSet_PlayerState> DefaultAttributeSetDataAsset;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Abilities|Attribute", meta=(AllowPrivateAccess=true))
	FAttributeSet_PlayerStateBaseValueRecord AttributeSetBaseValueRecord;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

private:
	void InitAbilityActorInformation();

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	
	UFUNCTION(BlueprintImplementableEvent,DisplayName="OnAfterInitAbilityActorInfo", Category="ZeroG|Character")
	void K2_OnAfterInitAbilityActorInfo();
	virtual void OnAfterInitAbilityActorInfo();
	
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
};
