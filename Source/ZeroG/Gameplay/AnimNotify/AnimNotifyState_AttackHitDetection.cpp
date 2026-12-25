// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_AttackHitDetection.h"

#include "Components/SkeletalMeshComponent.h"

#include "AttackNotifyHelpers.h"
#include "ZeroG/Player/ZeroGCharacter.h"

void UAnimNotifyState_AttackHitDetection::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                      float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (AZeroGCharacter* Player = Cast<AZeroGCharacter>(ZeroG::AttackNotify::GetOwner(MeshComp)))
	{
		Player->BeginHitWindow(this);
	}
	if (UHitDetectionComponent* Detection = ZeroG::AttackNotify::GetDetection(MeshComp))
	{
		Detection->UpdateSocketLocationsByDetectionType(DetectionType);
		Detection->UpdateSocketLocationLastFrameByDetectionType(DetectionType);
		Detection->ClearActorsBeHit(DetectionType);
	}
}

void UAnimNotifyState_AttackHitDetection::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
	if (UHitDetectionComponent* Detection = ZeroG::AttackNotify::GetDetection(MeshComp))
	{
		Detection->DoAttackTraceByDetectionType(DetectionType);
	}
}

void UAnimNotifyState_AttackHitDetection::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (AZeroGCharacter* Player = Cast<AZeroGCharacter>(ZeroG::AttackNotify::GetOwner(MeshComp)))
	{
		Player->EndHitWindow(this);
	}
	if (UHitDetectionComponent* Detection = ZeroG::AttackNotify::GetDetection(MeshComp))
	{
		Detection->UpdateSocketLocationsByDetectionType(DetectionType);
		Detection->UpdateSocketLocationLastFrameByDetectionType(DetectionType);
		Detection->ClearActorsBeHit(DetectionType);
	}
}

FString UAnimNotifyState_AttackHitDetection::GetNotifyName_Implementation() const
{
	const FString EnumString = UEnum::GetValueAsString(DetectionType);
	return EnumString;
}
