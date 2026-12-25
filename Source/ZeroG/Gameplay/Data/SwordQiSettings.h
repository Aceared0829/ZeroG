#pragma once

#include "CoreMinimal.h"
#include "SwordQiSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UNiagaraSystem;

/** Visual data replicated with the projectile. The wave mesh has unit extents along Y and Z. */
USTRUCT(BlueprintType)
struct FSwordQiVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	TObjectPtr<UMaterialInterface> WakeMaterial;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	FLinearColor Tint = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	TObjectPtr<UNiagaraSystem> Trail;

	/** Inclination for a thrust, or when a dedicated server has no evaluated pose. */
	UPROPERTY(EditAnywhere, Category = "Sword Qi", meta = (ClampMin = "-90", ClampMax = "90"))
	float InitialAngle = 0.f;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	bool bFollowSwing = true;
};

/** Authored on the notify for moves that release sword qi. Width and speed use UE centimeters. */
USTRUCT(BlueprintType)
struct FSwordQiSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, Category = "Sword Qi", meta = (ClampMin = "100", ClampMax = "6000"))
	float Speed = 2300.f;

	UPROPERTY(EditAnywhere, Category = "Sword Qi", meta = (ClampMin = "10", ClampMax = "160"))
	float HalfWidth = 46.f;

	UPROPERTY(EditAnywhere, Category = "Sword Qi", meta = (ClampMin = "10", ClampMax = "120"))
	float HalfHeight = 30.f;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	FSwordQiVisual Visual;
};

using FSwordQiHitTargets = TSet<TWeakObjectPtr<AActor>>;
