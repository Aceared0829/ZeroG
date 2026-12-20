#include "SwordQiWakeComponent.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
TAutoConsoleVariable<int32> CVarSwordQiWake(TEXT("ZeroG.SwordQi.Wake"), 1,
	TEXT("Enable cosmetic sword qi layers for newly spawned waves."));
}

USwordQiWakeComponent::USwordQiWakeComponent()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	SetStaticMesh(Plane.Object);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	SetVisibleInRayTracing(false);
	SetReceivesDecals(false);
	SetAbsolute(true, true, true);
	SetNumCustomDataFloats(3);
	Random.Initialize(7121);
}

bool USwordQiWakeComponent::IsWakeEnabled()
{
	return CVarSwordQiWake.GetValueOnGameThread() != 0;
}

void USwordQiWakeComponent::Start(UMaterialInterface* Material, const FLinearColor& Tint,
	float Width, const FQuat& Pose)
{
	if (!Material || !GetStaticMesh() || HalfWidth > 0.f)
	{
		return;
	}

	UMaterialInstanceDynamic* Instance = CreateDynamicMaterialInstance(0, Material);
	if (!Instance) return;
	Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
	HalfWidth = Width;
	PreviousPosition = GetOwner()->GetActorLocation();
	SetWorldLocation(PreviousPosition);
	Particles.Reserve(Capacity);
	Transforms.Init(FTransform(FQuat::Identity, PreviousPosition, FVector(0.001)), Capacity);
	AddInstances(Transforms, false, true, false);
	const FVector Forward = Pose.GetForwardVector();
	Emit(ELayer::Pressure, PreviousPosition + Forward * 65.f, Forward * 150.f,
		FRotationMatrix::MakeFromXY(Pose.GetRightVector(), Pose.GetUpVector()).ToQuat(),
		FVector2D(Width * 3.8, Width * 3.8), 0.22f, 0.65f);
	EmitDust(PreviousPosition, Forward);
}

void USwordQiWakeComponent::Emit(ELayer Layer, FVector Position, FVector Velocity, FQuat Rotation,
	FVector2D Size, float Lifetime, float Strength)
{
	if (Particles.Num() < Capacity)
	{
		Particles.Add({Layer, Position, Velocity, Rotation, Size, 0.f, Lifetime, Strength});
	}
}

void USwordQiWakeComponent::EmitDust(const FVector& Position, const FVector& Forward)
{
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SwordQiGround), false, GetOwner());
	Query.AddIgnoredActor(GetOwner()->GetOwner());
	if (!GetWorld()->LineTraceSingleByObjectType(Ground, Position, Position - FVector(0, 0, 170),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) || Ground.ImpactNormal.Z < 0.6)
	{
		return;
	}

	UE_LOG(LogTemp, VeryVerbose, TEXT("Qi dust on %s at %.1f cm"), *GetNameSafe(Ground.GetActor()), Ground.Distance);
	const FVector Normal = Ground.ImpactNormal;
	const FVector Side = FVector::CrossProduct(Normal, Forward).GetSafeNormal();
	const float Size = FMath::Clamp(HalfWidth * 1.4f, 55.f, 110.f);
	for (float Sign : {-1.f, 1.f})
	{
		const FVector Origin = Ground.ImpactPoint + Normal * 18.f + Side * (Sign * 28.f);
		Emit(ELayer::Dust, Origin, Side * (Sign * 235.f) + Normal * 135.f - Forward * 45.f,
			FRotationMatrix::MakeFromXY(Side + Forward * (Sign * 0.45f), Normal).ToQuat(),
			FVector2D(Size * 1.6, Size * 1.15), 0.24f, 0.72f);
	}
	Emit(ELayer::Pressure, Ground.ImpactPoint + Normal * 4.f, FVector::ZeroVector,
		FRotationMatrix::MakeFromZX(Normal, Forward).ToQuat(), FVector2D(Size * 2, Size * 2.7), 0.18f, 0.45f);
}

void USwordQiWakeComponent::EmitSparks(const FVector& Position, const FQuat& Pose, float Speed)
{
	const float Energy = FMath::Clamp(Speed / 3000.f, 0.15f, 1.3f);
	const FVector Side = Pose.GetRightVector();
	const FVector Up = Pose.GetUpVector();
	const float Span = Random.FRandRange(-1.f, 1.f);
	const FVector Origin = Position + Side * (Span * HalfWidth * 1.28f);
	const FVector Drift = Side * (Span * 460.f) + Up * Random.FRandRange(-260.f, 260.f);
	const FVector Velocity = Drift * Energy - Pose.GetForwardVector() * (Speed * 0.17f);
	Emit(ELayer::Spark, Origin, Velocity, FRotationMatrix::MakeFromXY(Velocity, Up).ToQuat(),
		FVector2D(Random.FRandRange(24.f, 64.f) * Energy, Random.FRandRange(2.f, 5.f)),
		Random.FRandRange(0.11f, 0.21f), 1.65f);
}

void USwordQiWakeComponent::Advance(float DeltaSeconds, const FQuat& Pose, bool bStopped)
{
	if (HalfWidth <= 0.f || DeltaSeconds <= 0.f) return;
	TRACE_CPUPROFILER_EVENT_SCOPE(ZeroG_SwordQiWake);

	const FVector Position = GetOwner()->GetActorLocation();
	const FVector Delta = Position - PreviousPosition;
	const float Distance = Delta.Size();
	const FVector Forward = Pose.GetForwardVector();
	const FQuat Face = FRotationMatrix::MakeFromXY(Pose.GetRightVector(), Pose.GetUpVector()).ToQuat();
	if (!bReleased && Distance > 0.f)
	{
		DistanceSinceEcho += Distance;
		if (DistanceSinceEcho >= 46.f)
		{
			DistanceSinceEcho = FMath::Fmod(DistanceSinceEcho, 46.f);
			Emit(ELayer::Echo, PreviousPosition, Forward * 180.f, Face,
				FVector2D(HalfWidth * 3.05f, HalfWidth * 1.38f), 0.138f, 0.68f);
		}
		DistanceSinceDust += Distance;
		if (DistanceSinceDust >= 160.f)
		{
			DistanceSinceDust = FMath::Fmod(DistanceSinceDust, 160.f);
			EmitDust(Position, Forward);
		}
		const float Speed = FMath::Min(Distance / DeltaSeconds, 4000.f);
		SparkBudget += Distance * Speed / 62000.f;
		const int32 Count = FMath::Min(FMath::FloorToInt(SparkBudget), 6);
		SparkBudget -= FMath::FloorToFloat(SparkBudget);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			EmitSparks(PreviousPosition + Delta * Random.FRand(), Pose, Speed);
		}
	}
	if (bStopped && !bReleased)
	{
		bReleased = true;
		Emit(ELayer::Pressure, Position - Forward * 10.f, -Forward * 45.f, Face,
			FVector2D(HalfWidth * 4.2f, HalfWidth * 4.2f), 0.22f, 0.95f);
	}
	PreviousPosition = Position;
	DrawParticles(DeltaSeconds);
}

void USwordQiWakeComponent::DrawParticles(float DeltaSeconds)
{
	for (int32 Index = Particles.Num() - 1; Index >= 0; --Index)
	{
		FParticle& Part = Particles[Index];
		Part.Age += DeltaSeconds;
		if (Part.Age >= Part.Lifetime)
		{
			Particles.RemoveAtSwap(Index, 1, EAllowShrinking::No);
		}
	}

	// Clear only slots vacated since the previous update.
	const int32 UpdateCount = FMath::Max(PreviousCount, Particles.Num());
	PreviousCount = Particles.Num();
	if (UpdateCount == 0) return;
	for (int32 Index = 0; Index < UpdateCount; ++Index)
	{
		if (!Particles.IsValidIndex(Index))
		{
			Transforms[Index] = FTransform(FQuat::Identity, PreviousPosition, FVector(0.001));
			continue;
		}
		FParticle& Part = Particles[Index];
		const float Age = Part.Age / Part.Lifetime;
		Part.Position += Part.Velocity * DeltaSeconds;
		float Scale = 1.f;
		if (Part.Layer == ELayer::Pressure || Part.Layer == ELayer::Dust)
		{
			Scale = 1.f - 0.84f * FMath::Square(1.f - Age);
		}
		else if (Part.Layer == ELayer::Spark)
		{
			Scale = 1.f - 0.7f * Age;
		}
		Transforms[Index] = FTransform(Part.Rotation, Part.Position,
			FVector(Part.Size.X * Scale * 0.01, Part.Size.Y * Scale * 0.01, 1.0));
		const float Data[] = {static_cast<float>(Part.Layer), Age, Part.Strength};
		SetCustomData(Index, MakeArrayView(Data), false);
	}
	BatchUpdateInstancesTransforms(0, MakeArrayView(Transforms.GetData(), UpdateCount), true, false, true);
	MarkRenderInstancesDirty();
}
