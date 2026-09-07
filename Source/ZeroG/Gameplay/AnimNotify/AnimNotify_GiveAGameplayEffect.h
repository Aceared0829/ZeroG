// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Templates/SubclassOf.h"
#include "AnimNotify_GiveAGameplayEffect.generated.h"

class UGameplayEffect;
/**
 * 
 */
UCLASS()
class ZEROG_API UAnimNotify_GiveAGameplayEffect : public UAnimNotify
{
	GENERATED_BODY()
	
protected:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	
public:
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="引用的GE类",Category="GameplayEffect")
	TSubclassOf<UGameplayEffect> GameplayEffectClassRef;
};
