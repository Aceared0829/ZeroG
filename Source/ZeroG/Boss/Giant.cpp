// Fill out your copyright notice in the Description page of Project Settings.


#include "Giant.h"

#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"

#include "Animation/AnimInstance.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

#include "Kismet/GameplayStatics.h"

#include "Sound/SoundCue.h"

#include "TimerManager.h"

#include "Components/SkeletalMeshComponent.h"

#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Components/HitDetectionComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/DataAsset_AttributeSet_PlayerState.h"


// Sets default values
AGiant::AGiant()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	checkf(AbilitySystemComponent, TEXT("AbilitySystemComponent is nullptr in %s"), *GetName());
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	
	AttributeSet_BossState = CreateDefaultSubobject<UAttributeSet_PlayerState>(TEXT("AttributeSet_ZeroGPlayer"));
	checkf(AttributeSet_BossState, TEXT("AttributeSet_ZeroGPlayer is nullptr in %s"), *GetName());
	
	BossAttackComp = CreateDefaultSubobject<UBossAttackComponent>(TEXT("BossAttackComp"));
	checkf(BossAttackComp, TEXT("BossAttackComp is nullptr in %s"), *GetName());
	
	HitDetectionComp = CreateDefaultSubobject<UHitDetectionComponent>(TEXT("HitDetectionComponent"));
	checkf(HitDetectionComp, TEXT("HitDetectionComponent is nullptr in %s"), *GetName());
	
	AttributeSet_AttackProperty = CreateDefaultSubobject<UAttributeSet_AttackProperty>(TEXT("AttributeSet_AttackProperty"));
	checkf(AttributeSet_AttackProperty, TEXT("AttributeSet_AttackProperty is nullptr in %s"), *GetName());
}

// Called when the game starts or when spawned
void AGiant::BeginPlay()
{
	Super::BeginPlay();
	
	InitAbilitySystemComponent();
	
	if (WeaponComponent)
	{
		WeaponComponent->OnTraceHit.AddDynamic(this, &AGiant::AttackPlayStutter);
		WeaponComponent->OnTraceHit.AddDynamic(this, &AGiant::PlayHitSound);
		WeaponComponent->OnTraceHit.AddDynamic(this, &AGiant::ActorBeDamaged);
	}
	if (HitDetectionComp)
	{
		HitDetectionComp->OnTraceHit.AddDynamic(this, &AGiant::AttackPlayStutter);
		HitDetectionComp->OnTraceHit.AddDynamic(this, &AGiant::PlayHitSound);
		HitDetectionComp->OnTraceHit.AddDynamic(this, &AGiant::ActorBeDamaged);
	}
}

// Called every frame
void AGiant::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Called to bind functionality to input
void AGiant::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}



void AGiant::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	
	InitAbilitySystemComponent();
}

void AGiant::InitAbilitySystemComponent()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	K2_OnAfterInitASC();
	OnAfterInitASC();
	UE_LOG(LogTemp, Warning, TEXT("After InitAbilityActorInfo"));
}

void AGiant::OnAfterInitASC()
{
	// Initialize dependent components only when ASC exists.
	if (!AbilitySystemComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("OnAfterInitASC skipped: AbilitySystemComponent is null on %s"), *GetName());
		return;
	}

	InitBossAttackCompASCRef();
	LoadAttributeSetDataAsset();
	GiveBossAttackAbility();
}

void AGiant::LoadAttributeSetDataAsset()
{
	if (DataAsset_AttributeSet_ZeroGPlayer.IsNull())
	{
		UE_LOG(LogTemp, Warning, TEXT("DataAsset_AttributeSet_ZeroGPlayer is not assigned on %s"), *GetName());
		return;
	}

	if (DataAsset_AttributeSet_ZeroGPlayer.IsValid())
	{
		OnAfterLoadAttributeSetDataAsset();
		return;
	}

	FStreamableManager& StreamableManager = UAssetManager::GetStreamableManager();
	StreamableManager.RequestAsyncLoad(
		DataAsset_AttributeSet_ZeroGPlayer.ToSoftObjectPath(),
		FStreamableDelegate::CreateUObject(this, &AGiant::OnAfterLoadAttributeSetDataAsset));
}

void AGiant::OnAfterLoadAttributeSetDataAsset()
{
	if (!AttributeSet_BossState)
	{
		UE_LOG(LogTemp, Warning, TEXT("AttributeSet_ZeroGPlayer is null on %s"), *GetName());
		return;
	}

	UDataAsset_AttributeSet_PlayerState* AttributeDataAsset = DataAsset_AttributeSet_ZeroGPlayer.Get();
	if (!AttributeDataAsset)
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to load DataAsset_AttributeSet_ZeroGPlayer on %s"), *GetName());
		return;
	}

	AttributeDataAsset->SetDefaultValueToAttributeSet(AttributeSet_BossState);
}

void AGiant::PlayHitSound(const FHitResult& HitResult)
{
	AActor* HitActor = HitResult.GetActor();
	if (!HitActor || HitActor->ActorHasTag(FName("NoStutter")))
	{
		UE_LOG(LogTemp, Verbose, TEXT("PlayHitSound: HitActor is null or has NoStutter tag, skipping hit sound"));
		return;
	}

	const EWeaponType CurrentWeaponType = EWeaponType::None;
	USoundCue* HitPounderSound = HitSoundMap.Contains(CurrentWeaponType) ? HitSoundMap[CurrentWeaponType] : nullptr;
	if (!HitPounderSound)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayHitSound: No hit sound found for weapon type %d"), (int32)CurrentWeaponType);
		return;
	}

	UGameplayStatics::PlaySoundAtLocation(GetWorld(), HitPounderSound, HitResult.ImpactPoint);
}

void AGiant::AttackPlayStutter(const FHitResult& HitResult)
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!CharacterMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("AttackPlayStutter: Mesh is null"));
		return;
	}

	UAnimInstance* AnimInstance = CharacterMesh->GetAnimInstance();
	if (!AnimInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("AttackPlayStutter: AnimInstance is null"));
		return;
	}

	AActor* HitActor = HitResult.GetActor();
	if (HitActor && HitActor->ActorHasTag(FName("NoStutter")))
	{
		UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: HitActor has NoStutter tag, skipping stutter"));
		return;
	}

	AnimInstance->Montage_SetPlayRate(AnimInstance->GetCurrentActiveMontage(),
	                                  AttackStutterSettings.MontageStutterPlayRate);

	auto ReturnMontagePlayRate = [AnimInstance, this]
	{
		UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: restore play rate"));
		AnimInstance->Montage_SetPlayRate(AnimInstance->GetCurrentActiveMontage(),
		                                  AttackStutterSettings.MontagePlayRateInit);
	};

	GetWorldTimerManager().SetTimer(StutterTimerHandle, ReturnMontagePlayRate,
	                                AttackStutterSettings.MontageStutterDuration, false);
}

bool AGiant::CanActorBeDamaged_Implementation(const FHitResult& HitResult) const
{
	UAbilitySystemComponent* OwnerAbilitySystemCompRef = GetAbilitySystemComponent();
	if (!OwnerAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: OwnerAbilitySystemCompRef is null!"));
		return false;
	}

	AActor* HitActor = HitResult.GetActor();
	if (!HitActor || !HitActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: HitActor is null or does not implement IAbilitySystemInterface!"));
		return false;
	}

	UAbilitySystemComponent* HitActorAbilitySystemCompRef = Cast<IAbilitySystemInterface>(HitActor)->GetAbilitySystemComponent();
	if (!HitActorAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: HitActorAbilitySystemCompRef is null!"));
		return false;
	}

	if (!HitActor->ActorHasTag(FName("BossEnemy")))
	{
		return false;
	}

	const bool bIsDodgeCommon = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgeCommon);
	const bool bIsDodgePerfect = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgePerfect);
	const bool bIsDamageCheck = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DamageCheck);
	const bool bIsUnbeatable = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_Unbeatable);
	
	if (bIsDodgePerfect)
	{
		return false;
	}

	if (bIsDodgeCommon && bIsDamageCheck)
	{
		if (!PerfectDodgeAbilityClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: PerfectDodgeAbilityClass is null"));
			return false;
		}

		const FGameplayAbilitySpec* AbilitySpec = HitActorAbilitySystemCompRef->FindAbilitySpecFromClass(PerfectDodgeAbilityClass);
		if (!AbilitySpec)
		{
			HitActorAbilitySystemCompRef->GiveAbility(FGameplayAbilitySpec(PerfectDodgeAbilityClass, 1, INDEX_NONE));
		}
		HitActorAbilitySystemCompRef->TryActivateAbilityByClass(PerfectDodgeAbilityClass);
		UE_LOG(LogTemp, Log, TEXT("CanActorBeDamaged_Implementation: Perfect dodge triggered, damage blocked."));
		return false;
	}

	if (bIsUnbeatable)
	{
		return false;
	}

	return true;
}

void AGiant::ActorBeDamaged(const FHitResult& HitResult)
{
	if (!ActorBeDamagedGEClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("ActorBeDamaged: ActorBeDamagedGEClass is null!"));
		return;
	}

	if (!CanActorBeDamaged(HitResult))
	{
		UE_LOG(LogTemp, Verbose, TEXT("ActorBeDamaged: CanActorBeDamaged returned false, skipping damage application"));
		return;
	}

	UAbilitySystemComponent* OwnerAbilitySystemCompRef = GetAbilitySystemComponent();
	if (!OwnerAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("ActorBeDamaged: OwnerAbilitySystemCompRef is null!"));
		return;
	}

	AActor* HitActor = HitResult.GetActor();
	if (!HitActor || !HitActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("ActorBeDamaged: HitActor is null or does not implement IAbilitySystemInterface!"));
		return;
	}

	UAbilitySystemComponent* HitActorAbilitySystemCompRef = Cast<IAbilitySystemInterface>(HitActor)->GetAbilitySystemComponent();
	if (!HitActorAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("ActorBeDamaged: HitActorAbilitySystemCompRef is null!"));
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("ActorBeDamaged: applying damage gameplay effect to target"));
	UGameplayEffect* GameplayEffect = ActorBeDamagedGEClass->GetDefaultObject<UGameplayEffect>();
	OwnerAbilitySystemCompRef->ApplyGameplayEffectToTarget(
		GameplayEffect,
		HitActorAbilitySystemCompRef,
		1,
		OwnerAbilitySystemCompRef->MakeEffectContext());
}

UComboComponent* AGiant::GetComboComponent_Implementation()
{
	return nullptr;
}

UMotionWarpingComponent* AGiant::GetMotionWarpingComponent_Implementation()
{
	return MotionWarpingComponent;
}

//这两个不用，所以直接返回空就行
UWeaponComponent* AGiant::GetWeaponComponent_Implementation()
{
	return WeaponComponent;
}

UAttackBoxComponent* AGiant::GetAttackBoxComponent_Implementation()
{
	return AttackBoxComponent;
}

UHitDetectionComponent* AGiant::GetHitDetectionComponent_Implementation() const
{
	return HitDetectionComp;
}

USkeletalMeshComponent* AGiant::InitializeMeshReference_Implementation()
{
	return GetMesh();
}

void AGiant::StoreMontagePlayRate_Implementation(const float& InRate)
{
	IAttackSystemInterface::StoreMontagePlayRate_Implementation(InRate);
	AttackStutterSettings.MontagePlayRateInit = InRate;
}
