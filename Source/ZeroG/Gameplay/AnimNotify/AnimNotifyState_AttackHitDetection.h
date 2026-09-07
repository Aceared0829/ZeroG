// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"

#include "ZeroG/Gameplay/Components/HitDetectionComponent.h"

#include "AnimNotifyState_AttackHitDetection.generated.h"

class UHitDetectionComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API UAnimNotifyState_AttackHitDetection : public UAnimNotifyState
{
	GENERATED_BODY()

protected:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	                         const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime,
	                        const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                       const FAnimNotifyEventReference& EventReference) override;
	
	virtual FString GetNotifyName_Implementation() const override;
	                       
private:
	TWeakObjectPtr<UHitDetectionComponent> HitDetectionComponent;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="命中检测类型", Category="AttackHitDetection|AnimNotifyState")
	EDetectionType DetectionType = EDetectionType::LeftArm;
};
