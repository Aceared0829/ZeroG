#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SwordQiWakeComponent.generated.h"

/** Local visual history. No replicated particle state or gameplay collision. */
UCLASS()
class USwordQiWakeComponent final : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	USwordQiWakeComponent();
	static bool IsWakeEnabled();
	void Start(UMaterialInterface* Material, const FLinearColor& Tint, float Width, const FQuat& Pose);
	void Advance(float DeltaSeconds, const FQuat& Pose, bool bStopped);

private:
	enum class ELayer : uint8 { Echo, Pressure, Dust, Spark };
	struct FParticle
	{
		ELayer Layer;
		FVector Position;
		FVector Velocity;
		FQuat Rotation;
		FVector2D Size;
		float Age;
		float Lifetime;
		float Strength;
	};

	void Emit(ELayer Layer, FVector Position, FVector Velocity, FQuat Rotation, FVector2D Size,
		float Lifetime, float Strength);
	void EmitDust(const FVector& Position, const FVector& Forward);
	void EmitSparks(const FVector& Position, const FQuat& Pose, float Speed);
	void DrawParticles(float DeltaSeconds);

	static constexpr int32 Capacity = 36;
	TArray<FParticle> Particles;
	TArray<FTransform> Transforms;
	FVector PreviousPosition = FVector::ZeroVector;
	int32 PreviousCount = 0;
	float HalfWidth = 0.f;
	float DistanceSinceEcho = 0.f;
	float DistanceSinceDust = 0.f;
	float SparkBudget = 0.f;
	bool bReleased = false;
	FRandomStream Random;
};
