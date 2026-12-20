// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ZeroG/Gameplay/Data/SwordQiSettings.h"
#include "AnimNotifyState_WeaponDoTrace.generated.h"

class UNiagaraSystem;

UCLASS()
class ZEROG_API UAnimNotifyState_WeaponDoTrace : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Presentation")
	TObjectPtr<UNiagaraSystem> SwingEffect;

	UPROPERTY(EditAnywhere, Category = "Presentation")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditAnywhere, Category = "Presentation", meta = (ClampMin = "0.01"))
	float ImpactScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Sword Qi")
	FSwordQiSettings SwordQi;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	                         const FAnimNotifyEventReference& EventReference) override;
	
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                       const FAnimNotifyEventReference& EventReference) override;
};
