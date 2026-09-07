// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState_AttackHitDetection.h"

#include "Components/SkeletalMeshComponent.h"

#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

void UAnimNotifyState_AttackHitDetection::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                      float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	AActor* OwnerActor = MeshComp->GetOwner();
	if(OwnerActor&&OwnerActor->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		if (HitDetectionComponent = IAttackSystemInterface::Execute_GetHitDetectionComponent(OwnerActor);
			HitDetectionComponent.IsValid())
		{
			HitDetectionComponent.Get()->UpdateSocketLocationsByDetectionType(DetectionType);
			HitDetectionComponent.Get()->UpdateSocketLocationLastFrameByDetectionType(DetectionType);
			HitDetectionComponent->ClearActorsBeHit(DetectionType);
		}
		else
		{
			UE_LOG(LogTemp, Warning,
			       TEXT("Owner actor implements IHitDetectionInterface but GetHitDetectionComponent returned null!"));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Owner actor does not implement IHitDetectionInterface!"));
	}
}

void UAnimNotifyState_AttackHitDetection::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
	if (HitDetectionComponent.IsValid())
	{
		HitDetectionComponent.Get()->DoAttackTraceByDetectionType(DetectionType);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("HitDetectionComponent is not valid during NotifyTick!"));
	}
}

void UAnimNotifyState_AttackHitDetection::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (HitDetectionComponent.IsValid())
	{
		HitDetectionComponent.Get()->UpdateSocketLocationsByDetectionType(DetectionType);
		HitDetectionComponent.Get()->UpdateSocketLocationLastFrameByDetectionType(DetectionType);
		HitDetectionComponent->ClearActorsBeHit(DetectionType);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("HitDetectionComponent is not valid during NotifyEnd!"));
	}
}

FString UAnimNotifyState_AttackHitDetection::GetNotifyName_Implementation() const
{
	const FString EnumString = UEnum::GetValueAsString(DetectionType);
	return EnumString;
}
