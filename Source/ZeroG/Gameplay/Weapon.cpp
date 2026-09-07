// Fill out your copyright notice in the Description page of Project Settings.


#include "Weapon.h"

#include "Components/StaticMeshComponent.h"


// Sets default values
AWeapon::AWeapon()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	
	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	RootComponent = WeaponMesh;
	
	WeaponSwingEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("WeaponSwingEffect"));
	WeaponSwingEffect->SetupAttachment(RootComponent);
	WeaponSwingEffect->SetAutoActivate(false);
	//默认关闭特效
	bIsWeaponSwingEffectActive = true;
}

// Called when the game starts or when spawned
void AWeapon::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void AWeapon::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

