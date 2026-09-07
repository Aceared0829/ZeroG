// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Runtime/AIModule/Classes/BehaviorTree/BTTaskNode.h"
#include "BTTask_BossAttack.generated.h"

class UBossAttackComponent;
class UBehaviorTreeComponent;
/**
 * 
 */
UCLASS()
class ZEROG_API UBTTask_BossAttack : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossAttack();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

protected:
	void HandleAttackFinished(bool bSucceeded);

	TWeakObjectPtr<UBossAttackComponent> BossAttackComp;
	TWeakObjectPtr<UBehaviorTreeComponent> CachedOwnerComp;
	FDelegateHandle AttackFinishedHandle;
};
