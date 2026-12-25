// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "BossAttackInterface.h"
#include "Engine/HitResult.h"

#include "Components/BossAttackComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.h"

#include "ZeroG/Gameplay/Helpers/AttackStutter.h"
#include "ZeroG/Gameplay/Data/MontageData.h"
#include "ZeroG/Gameplay/Data/kongFuData.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"
#include "ZeroG/Gameplay/Interface/MotionWarpingCompInterface.h"
#include "ZeroG/Gameplay/Interface/WeaponCompInterface.h"
#include "ZeroG/Gameplay/Interface/AttackBoxCompInterface.h"
#include "ZeroG/Gameplay/Interface/HitDetectionCompInterface.h"
#include "ZeroG/Gameplay/Interface/AttackMeshCompInterface.h"

#include "Giant.generated.h"

class UAttributeSet_AttackProperty;
class UDataAsset_AttributeSet_PlayerState;
class UBossAttackComponent;
class UAttributeSet_PlayerState;
class UAttackBoxComponent;
class UMotionWarpingComponent;
class UWeaponComponent;
class UGameplayAbility;
class UGameplayEffect;
class USoundCue;

UCLASS()
class ZEROG_API AGiant : public ACharacterBase,
                         public IAbilitySystemInterface,
                         public IBossAttackInterface,
                         public IAttackSystemInterface,
                         public IMotionWarpingCompInterface,
                         public IWeaponCompInterface,
                         public IAttackBoxCompInterface,
                         public IHitDetectionCompInterface,
                         public IAttackMeshCompInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AGiant();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AbilitySystem")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AbilitySystem")
	TObjectPtr<UAttributeSet_PlayerState> AttributeSet_BossState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AbilitySystem")
	TObjectPtr<UAttributeSet_AttackProperty> AttributeSet_AttackProperty;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss")
	TObjectPtr<UBossAttackComponent> BossAttackComp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	TObjectPtr<UHitDetectionComponent> HitDetectionComp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	TObjectPtr<UWeaponComponent> WeaponComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Boss")
	TObjectPtr<UAttackBoxComponent> AttackBoxComponent;

	// 击中音效设置
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TMap<EWeaponType, USoundCue*> HitSoundMap;

	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void PlayHitSound(const FHitResult& HitResult);

	// 卡刀手感相关设置, 想要某些Actor被攻击不触发卡刀手感，可以在它们的Actor标签里添加"NoStutter"标签
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	FAttackStutterSettings AttackStutterSettings;

	// 不要主动调用它，调试时候用了一下
	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void AttackPlayStutter(const FHitResult& HitResult);
	FAttackStutter AttackStutter;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TSubclassOf<UGameplayEffect> ActorBeDamagedGEClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TSubclassOf<UGameplayAbility> PerfectDodgeAbilityClass;

	UFUNCTION(BlueprintNativeEvent, Category = "Combo|Settings")
	bool CanActorBeDamaged(const FHitResult& HitResult) const;
	bool CanActorBeDamaged_Implementation(const FHitResult& HitResult) const;

	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void ActorBeDamaged(const FHitResult& HitResult);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, DisplayName="初始化属性数据资产引用", Category="AbilitySystem")
	TSoftObjectPtr<UDataAsset_AttributeSet_PlayerState> DataAsset_AttributeSet_ZeroGPlayer;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;


	virtual void PossessedBy(AController* NewController) override;

	void InitAbilitySystemComponent();

	UFUNCTION(BlueprintImplementableEvent)
	void K2_OnAfterInitASC();
	virtual void OnAfterInitASC();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override
	{
		return AbilitySystemComponent;
	}

	void InitBossAttackCompASCRef() const
	{
		if (BossAttackComp)
		{
			BossAttackComp->InitializeASCRef(GetAbilitySystemComponent());
		}
	}

	void GiveBossAttackAbility() const
	{
		if (BossAttackComp)
		{
			if (!BossAttackComp->BossAttackAbilityClass)
			{
				UE_LOG(LogTemp, Warning,
				       TEXT("AGiant::GiveBossAttackAbility BossAttackAbilityClass is not set on BossAttackComp."));
				return;
			}

			if (AbilitySystemComponent)
			{
				FGameplayAbilitySpec AbilitySpec = AbilitySystemComponent->BuildAbilitySpecFromClass(
					BossAttackComp->BossAttackAbilityClass, 1, INDEX_NONE);
				AbilitySystemComponent->GiveAbility(AbilitySpec);
				UE_LOG(LogTemp, Warning,
				       TEXT("AGiant::GiveBossAttackAbility Given ability %s to AbilitySystemComponent."),
				       *GetNameSafe(BossAttackComp->BossAttackAbilityClass));
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("AGiant::GiveBossAttackAbility AbilitySystemComponent is invalid."));
			}
		}
	}

public:
	virtual UMotionWarpingComponent* GetMotionWarpingComponent_Implementation() override;

	virtual UBossAttackComponent* GetBossAttackComponent_Implementation() const override
	{
		return BossAttackComp;
	}

	virtual UWeaponComponent* GetWeaponComponent_Implementation() override;
	virtual UAttackBoxComponent* GetAttackBoxComponent_Implementation() override;
	virtual UHitDetectionComponent* GetHitDetectionComponent_Implementation() const override;
	virtual USkeletalMeshComponent* GetAttackMeshComponent_Implementation() override;
	virtual void StoreMontagePlayRate_Implementation(const float& InRate) override;

private:
	void LoadAttributeSetDataAsset();
	void OnAfterLoadAttributeSetDataAsset();
};
