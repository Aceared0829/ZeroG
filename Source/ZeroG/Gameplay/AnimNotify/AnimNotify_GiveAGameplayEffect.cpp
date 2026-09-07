// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotify_GiveAGameplayEffect.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"

#include "Components/SkeletalMeshComponent.h"


void UAnimNotify_GiveAGameplayEffect::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                             const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	// 1. 获取拥有者 Actor，无效则返回
	AActor* Actor = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Actor)
	{
		UE_LOG(LogTemp, Error, TEXT("Actor is nullptr"));
		return;
	}
 
	// 2. 获取 AbilitySystemComponent (ASC)，通过接口获取更高效
	IAbilitySystemInterface* ASInterface = Cast<IAbilitySystemInterface>(Actor);
	UAbilitySystemComponent* ASC = ASInterface ? ASInterface->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		UE_LOG(LogTemp, Error, TEXT("AbilitySystemComponent is nullptr on Actor: %s"), *Actor->GetName());
		return;
	}
 
	// 3. 检查 GE 类是否已配置
	if (!GameplayEffectClassRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("GameplayEffectClassRef is not set in AnimNotify"));
		return;
	}
 
	// 4. 创建效果上下文并应用 GE
	// 注：Level 通常至少为 1.0f，0 可能会导致某些计算失效
	UGameplayEffect* GameplayEffect = GameplayEffectClassRef->GetDefaultObject<UGameplayEffect>();
	
	FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
	EffectContext.AddSourceObject(Actor); // 设置来源对象
 
	// 应用效果到自身 (Elimination 逻辑通常在此处理属性变更)
	ASC->ApplyGameplayEffectToSelf(GameplayEffect, 1.0f, EffectContext);
	
	UE_LOG(LogTemp, Log, TEXT("Successfully applied GE to %s"), *Actor->GetName());
}
