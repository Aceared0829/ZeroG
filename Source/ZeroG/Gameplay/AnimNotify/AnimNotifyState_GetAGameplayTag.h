// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_GetAGameplayTag.generated.h"

/**
 * 可以用来在动画通知状态开始时获取一个GameplayTag，并在状态结束时移除该标签
 * 攻击动画中可以使用这个来标记攻击状态，从而触发伤害判定等逻辑
 * 或者说攻击窗口等等
 */
UCLASS()
class ZEROG_API UAnimNotifyState_GetAGameplayTag : public UAnimNotifyState
{
	GENERATED_BODY()

protected:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	                         const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	                       const FAnimNotifyEventReference& EventReference) override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AnimNotifySettings")
	FGameplayTag GameplayTagToGet;
};
