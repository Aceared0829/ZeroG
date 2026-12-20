// Fill out your copyright notice in the Description page of Project Settings.


#include "TestDamageActor.h"

#include "AbilitySystemComponent.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"


// Sets default values
ATestDamageActor::ATestDamageActor()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	checkf(AbilitySystemComponent, TEXT("AbilitySystemComponent is nullptr in %s"), *GetName());
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	AttributeSet_ZeroGPlayer = CreateDefaultSubobject<UAttributeSet_PlayerState>(TEXT("AttributeSet_ZeroGPlayer"));
	
}

// Called when the game starts or when spawned
void ATestDamageActor::BeginPlay()
{
	Super::BeginPlay();
	// BP_TDA rotates its health widget toward the local camera. Dedicated servers have none.
	if (GetNetMode() == NM_DedicatedServer) SetActorTickEnabled(false);
	
	InitAbilityActorInformation();
}

void ATestDamageActor::InitAbilityActorInformation()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	K2_OnAfterInitAbilityActorInfo();
	OnAfterInitAbilityActorInfo();
	UE_LOG(LogTemp, Warning, TEXT("After InitAbilityActorInfo"));
}

// Called every frame
void ATestDamageActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

void ATestDamageActor::OnAfterInitAbilityActorInfo()
{
	if (!IsValid(DefaultAttributeSetDataAsset))
	{
		UE_LOG(LogTemp, Warning, TEXT("AZeroGCharacter::OnAfterInitAbilityActorInfo DefaultAttributeSetDataAsset is null"));
		return;
	}
	DefaultAttributeSetDataAsset->SetDefaultValueToAttributeSet(AttributeSet_ZeroGPlayer.Get());
	AttributeSetBaseValueRecord = FAttributeSet_PlayerStateBaseValueRecord(
		AttributeSet_ZeroGPlayer->GetMaxHealth(),
		AttributeSet_ZeroGPlayer->GetAttack(),
		AttributeSet_ZeroGPlayer->GetDefense(),
		AttributeSet_ZeroGPlayer->GetDamageReductionPercent()
	);
}

UAbilitySystemComponent* ATestDamageActor::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

