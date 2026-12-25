#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "ZeroG/Gameplay/Data/SwordQiSettings.h"
#include "SwordQiProjectile.generated.h"

class AZeroGCharacter;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class USwordQiWakeComponent;
class UStaticMeshComponent;

/** A short-lived, server-swept wave. Collision and damage are resolved only by the server. */
UCLASS()
class ZEROG_API ASwordQiProjectile : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Range = 1000.f;

	ASwordQiProjectile();
	void Initialize(const FSwordQiSettings& Settings, ECollisionChannel Channel, FGameplayEffectSpecHandle Damage,
		TSharedPtr<FSwordQiHitTargets> HitTargets);
	bool IsDissolving() const { return bDissolving; }
	void ShowBladeContact(const FHitResult& Hit);
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_Visual();

	UFUNCTION()
	void OnRep_Dissolving();

	void BeginDissolve(bool bHitEnemy);
	void SampleBlade(float DeltaSeconds);
	void UpdateWavePose();

	UPROPERTY(ReplicatedUsing = OnRep_Visual)
	float BladeAngle = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Trail;

	UPROPERTY(Transient)
	TObjectPtr<USwordQiWakeComponent> Wake;

	TWeakObjectPtr<UStaticMeshComponent> Blade;
	FVector InitialTip = FVector::ZeroVector;
	float SampleTime = 0.f;
	float PeakSweep = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Sword Qi")
	TObjectPtr<UStaticMeshComponent> Wave;

	UPROPERTY(ReplicatedUsing = OnRep_Visual)
	FSwordQiVisual Visual;

	UPROPERTY(ReplicatedUsing = OnRep_Visual)
	FVector2D WaveExtent = FVector2D(46, 30);

	UPROPERTY(ReplicatedUsing = OnRep_Dissolving)
	bool bDissolving = false;

	UPROPERTY(Replicated)
	bool bBrightDissolve = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WaveMaterial;

	float DissolveElapsed = 0.f;
	float FlightSpeed = 2300.f;
	float DistanceTravelled = 0.f;
	ECollisionChannel TraceChannel = ECC_Visibility;
	UPROPERTY(Transient)
	FGameplayEffectSpecHandle DamageSpec;
	TSharedPtr<FSwordQiHitTargets> HitTargets;
	FCollisionQueryParams QueryParams;
};
