// Copyright ZhaoZining. All Rights Reserved.

/** @brief 从模型当前姿态采样世界空间插槽，并执行肢体链和帧间运动的命中检测。 */


#include "HitDetectionComponent.h"

#include "DrawDebugHelpers.h"
#include "KismetTraceUtils.h"

#include "Components/SkeletalMeshComponent.h"

#include "Engine/World.h"

#include "GameFramework/Character.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ZeroG/Gameplay/Helpers/TraceHelpers.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"


UHitDetectionComponent::UHitDetectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}


void UHitDetectionComponent::BeginPlay()
{
	Super::BeginPlay();
	
	TraceQueryParams.AddIgnoredActor(GetOwner());
	InitializeMeshRef();
}

void UHitDetectionComponent::DoAttackTraceByDetectionType(const EDetectionType& DetectionType)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UHitDetectionComponent::DoAttackTraceByDetectionType);
	check(IsInGameThread());

	if (!MeshRef.IsValid() || !GetWorld())
	{
		return;
	}

	if (!HitDetectionInfoMap.Contains(DetectionType))
	{
		UE_LOG(LogTemp, Warning, TEXT("Detection type not found"));
		return;
	}
	FDetectionInfo& DetectionInfo = HitDetectionInfoMap[DetectionType];
	if (DetectionInfo.SocketTags.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("DetectionInfo for DetectionType %d has empty SocketTags"), static_cast<uint8>(DetectionType));
		return;
	}
	//更新当前检测类型对应的插槽位置
	UpdateSocketLocationsByDetectionType(DetectionType);
	
	FName SocketName = DetectionInfo.SocketTags[0];
	FName SocketName_Last = DetectionInfo.SocketTags[0];
	
	for (int32 i = 1; i < DetectionInfo.SocketTags.Num(); ++i)
	{
		SocketName = DetectionInfo.SocketTags[i];
		
		const FVector TraceStart = DetectionInfo.SocketLocations[SocketName_Last];
		const FVector TraceEnd = DetectionInfo.SocketLocations[SocketName];
		
		// Step 1: Socket 链覆盖 — Sweep 自带路径检测
		DoTraceByDetectionType(TraceStart, TraceEnd, DetectionType);
		
		// Step 2: 帧间移动补偿
		const FVector* LastFramePos = DetectionInfo.LastSocketLocations.Find(SocketName);
		if (LastFramePos)
		{
			if (TraceType == ETraceShapeType::LineTrace)
			{
				// LineTrace 没有 Sweep 语义，手动插值
				constexpr float StepSize = 5.0f;
				const float Distance = FVector::Distance(*LastFramePos, TraceEnd);
				const int32 Steps = FMath::Max(1,FMath::CeilToInt(Distance/StepSize));
				
				FVector LastStepPos = *LastFramePos;
				for (int32 Step = 1;Step<=Steps;++Step)
				{
					const float Alpha = static_cast<float>(Step)/static_cast<float>(Steps);
					const FVector InterPos = FMath::Lerp(*LastFramePos,TraceEnd,Alpha);
					DoTraceByDetectionType(LastStepPos,InterPos,DetectionType);
					LastStepPos = InterPos;
				}
			}
			else
			{
				// ★ Sweep (Box/Sphere/Capsule) 自带路径检测，一次调用覆盖帧间移动，无需手动插值
				DoTraceByDetectionType(*LastFramePos, TraceEnd, DetectionType);
			}
		}
		
		SocketName_Last = SocketName;
	}
	
	DetectionInfo.LastSocketLocations = DetectionInfo.SocketLocations;
}

void UHitDetectionComponent::DoTraceByDetectionType(const FVector& Start, const FVector& End,
                                                          const EDetectionType& DetectionType)
{
	if (!HitDetectionInfoMap.Contains(DetectionType))
	{
		UE_LOG(LogTemp, Warning, TEXT("HitDetectionInfoMap does not contain DetectionType: %d"), static_cast<uint8>(DetectionType));
		return;
	}
	FDetectionInfo& DetectionInfo = HitDetectionInfoMap[DetectionType];
	DoTraceBase(Start, End, DetectionInfo);
}

void UHitDetectionComponent::DoTraceBase(const FVector& Start, const FVector& End,
	FDetectionInfo& DetectionInfo)
{
	switch (TraceNums)
	{
	case ETraceNums::Single:
		switch (TraceType)
		{
		case ETraceShapeType::LineTrace:
			DoSingleLineTrace(Start, End, DetectionInfo);
			break;
		case ETraceShapeType::BoxTrace:
			DoSingleBoxTrace(Start, End, DetectionShapeSettings.BoxHalfSize, DetectionInfo);
			break;
		case ETraceShapeType::SphereTrace:
			DoSingleSphereTrace(Start, End, DetectionShapeSettings.SphereRadius, DetectionInfo);
			break;
		case ETraceShapeType::CapsuleTrace:
			DoSingleCapsuleTrace(Start, End, DetectionShapeSettings.CapsuleRadius, DetectionShapeSettings.CapsuleHalfHeight, DetectionInfo);
			break;
		}
		break;
	case ETraceNums::Multiply:
		switch (TraceType)
		{
		case ETraceShapeType::LineTrace:
			DoMultiLineTrace(Start, End, DetectionInfo);
			break;
		case ETraceShapeType::BoxTrace:
			DoMultiBoxTrace(Start, End, DetectionShapeSettings.BoxHalfSize, DetectionInfo);
			break;
		case ETraceShapeType::SphereTrace:
			DoMultiSphereTrace(Start, End, DetectionShapeSettings.SphereRadius, DetectionInfo);
			break;
		case ETraceShapeType::CapsuleTrace:
			DoMultiCapsuleTrace(Start, End, DetectionShapeSettings.CapsuleRadius, DetectionShapeSettings.CapsuleHalfHeight, DetectionInfo);
			break;
		}
		break;
	}
}

void UHitDetectionComponent::DoSingleLineTrace(const FVector& Start, const FVector& End,
                                               FDetectionInfo& DetectionInfo)
{
	FHitResult HitResult;
	bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, Start, End, TraceChannel, TraceQueryParams,
	                                                 TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLineTraceSingle(GetWorld(), Start, End, DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor,
	                         DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoMultiLineTrace(const FVector& Start, const FVector& End,
                                              FDetectionInfo& DetectionInfo)
{
	TArray<FHitResult> HitResults;
	bool bHit = GetWorld()->LineTraceMultiByChannel(HitResults, Start, End, TraceChannel, TraceQueryParams,
	                                                TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLineTraceMulti(GetWorld(), Start, End, DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor,
	                        DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoSingleBoxTrace(const FVector& Start, const FVector& End, const FVector& HalfSize,
                                              FDetectionInfo& DetectionInfo)
{
	FHitResult HitResult;
	const FQuat BoneQuat = MeshRef->GetSocketQuaternion(DetectionInfo.BoneName);
	FCollisionShape Shape = FCollisionShape::MakeBox(HalfSize);
	bool bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                             BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugBoxTraceSingle(GetWorld(), Start, End,
	                        HalfSize,
	                        BoneQuat.Rotator(),
	                        DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoMultiBoxTrace(const FVector& Start, const FVector& End, const FVector& HalfSize,
                                             FDetectionInfo& DetectionInfo)
{
	TArray<FHitResult> HitResults;
	const FQuat BoneQuat = MeshRef->GetSocketQuaternion(DetectionInfo.BoneName);
	FCollisionShape Shape = FCollisionShape::MakeBox(HalfSize);
	bool bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                            BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugBoxTraceMulti(GetWorld(), Start, End,
	                       HalfSize,
	                       BoneQuat.Rotator(),
	                       DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoSingleSphereTrace(const FVector& Start, const FVector& End, const float& Radius,
                                                 FDetectionInfo& DetectionInfo)
{
	FHitResult HitResult;
	const FQuat BoneQuat = FQuat::Identity;
	FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	bool bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                             BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphereTraceSingle(GetWorld(), Start, End,
	                           Radius, DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoMultiSphereTrace(const FVector& Start, const FVector& End, const float& Radius,
                                                FDetectionInfo& DetectionInfo)
{
	TArray<FHitResult> HitResults;
	const FQuat BoneQuat = FQuat::Identity;
	FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	bool bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                            BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphereTraceMulti(GetWorld(), Start, End,
	                          Radius, DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoSingleCapsuleTrace(const FVector& Start, const FVector& End, const float& Radius,
                                                  const float& HalfHeight, FDetectionInfo& DetectionInfo)
{
	FHitResult HitResult;
	const FQuat BoneQuat = MeshRef->GetSocketQuaternion(DetectionInfo.BoneName);
	FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	bool bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                             BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceSingle(GetWorld(), Start, End,
	                            Radius,
	                            HalfHeight,
	                            BoneQuat.Rotator(),
	                            DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::DoMultiCapsuleTrace(const FVector& Start, const FVector& End, const float& Radius,
	const float& HalfHeight, FDetectionInfo& DetectionInfo)
{
	TArray<FHitResult> HitResults;
	const FQuat BoneQuat = MeshRef->GetSocketQuaternion(DetectionInfo.BoneName);
	FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	bool bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                            BoneQuat, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceMulti(GetWorld(), Start, End,
	                           Radius,
	                           HalfHeight,
	                           DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, DetectionInfo.ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UHitDetectionComponent::UpdateSocketLocationsByDetectionType(const EDetectionType& DetectionType)
{
	check(IsInGameThread());
	if (!MeshRef.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Mesh reference is null! Cannot update socket locations."));
		return;
	}

	FDetectionInfo* DetectionInfoPtr = HitDetectionInfoMap.Find(DetectionType);
	if (!DetectionInfoPtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("Mesh reference is null! Cannot update socket locations."));
		return;
	}
	FDetectionInfo& DetectionInfo = *DetectionInfoPtr;
	for (const FName& SocketTag : DetectionInfo.SocketTags)
	{
		if (!SocketTag.IsValid())
		{
			continue;
		}

		FVector& Location = DetectionInfo.SocketLocations.FindOrAdd(SocketTag);
		Location = MeshRef->GetSocketLocation(SocketTag);
		// 新增插槽没有历史样本时，从当前世界位置开始，避免产生通往原点的检测路径。
		DetectionInfo.LastSocketLocations.FindOrAdd(SocketTag, Location);
	}
}

void UHitDetectionComponent::UpdateSocketLocationLastFrameByDetectionType(const EDetectionType& DetectionType)
{
	check(IsInGameThread());
	if (!MeshRef.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Mesh reference is null! Cannot update socket locations."));
		return;
	}

	FDetectionInfo* DetectionInfoPtr = HitDetectionInfoMap.Find(DetectionType);
	if (!DetectionInfoPtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("Mesh reference is null! Cannot update last frame socket locations."));
		return;
	}
	FDetectionInfo& DetectionInfo = *DetectionInfoPtr;
	for (const FName& SocketTag : DetectionInfo.SocketTags)
	{
		if (!SocketTag.IsValid())
		{
			continue;
		}

		FVector& Location = DetectionInfo.LastSocketLocations.FindOrAdd(SocketTag);
		Location = MeshRef->GetSocketLocation(SocketTag);
	}
}

void UHitDetectionComponent::InitAllSocketLocations()
{
	for (auto&[DetectionType, DetectionInfo] : HitDetectionInfoMap)
	{
		DetectionInfo.InitializeSocketLocations();
	}
	UpdateAllSocketLocations();
}

void UHitDetectionComponent::UpdateAllSocketLocations()
{
	for (auto&[DetectionType, DetectionInfo] : HitDetectionInfoMap)
	{
		UpdateSocketLocationsByDetectionType(DetectionType);
		UpdateSocketLocationLastFrameByDetectionType(DetectionType);
	}
}

// Called every frame
void UHitDetectionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UHitDetectionComponent::HandleTraceHit(const FHitResult& HitResult)
{
	OnTraceHit.Broadcast(HitResult);
}

void UHitDetectionComponent::OnPostMeshRefInitialization_Implementation()
{
	InitAllSocketLocations();
}

void UHitDetectionComponent::InitializeMeshRef()
{
	if (!GetOwner()->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Owner actor does not implement IHitDetectionInterface!"));
		return;
	}
	USkeletalMeshComponent* MeshComp = IAttackSystemInterface::Execute_InitializeMeshReference(GetOwner());
	if (!MeshComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to initialize mesh reference!"));
		return;
	}
	MeshRef = MeshComp;
	OnPostMeshRefInitialization();
}
