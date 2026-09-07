// Fill out your copyright notice in the Description page of Project Settings.


#include "BTTask_BossAttack.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

#include "ZeroG/Boss/BossAttackInterface.h"
#include "ZeroG/Boss/Components/BossAttackComponent.h"
#include "ZeroG/Boss/LogZeroGBoss.h"

UBTTask_BossAttack::UBTTask_BossAttack()
{
	NodeName = TEXT("Boss Attack");
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_BossAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BTTask::BossAttack] ExecuteTask START"));

	AAIController* AIController = OwnerComp.GetAIOwner();
	if (!IsValid(AIController))
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BTTask::BossAttack] AIController invalid"));
		return EBTNodeResult::Failed;
	}

	APawn* ControlledPawn = AIController->GetPawn();
	if (!IsValid(ControlledPawn))
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BTTask::BossAttack] ControlledPawn invalid"));
		return EBTNodeResult::Failed;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BTTask::BossAttack] Pawn=%s"), *ControlledPawn->GetName());

	if (!ControlledPawn->GetClass()->ImplementsInterface(UBossAttackInterface::StaticClass()))
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BTTask::BossAttack] %s missing IBossAttackInterface"), *GetNameSafe(ControlledPawn));
		return EBTNodeResult::Failed;
	}
	
	UBossAttackComponent* AttackComponent = IBossAttackInterface::Execute_GetBossAttackComponent(ControlledPawn);
	if (!IsValid(AttackComponent))
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BTTask::BossAttack] BossAttackComponent null on %s"), *ControlledPawn->GetName());
		return EBTNodeResult::Failed;
	}

	if (BossAttackComp.IsValid() && AttackFinishedHandle.IsValid())
	{
		BossAttackComp->OnAttackFinished().Remove(AttackFinishedHandle);
		AttackFinishedHandle.Reset();
	}

	BossAttackComp = AttackComponent;
	CachedOwnerComp = &OwnerComp;
	AttackFinishedHandle = AttackComponent->OnAttackFinished().AddUObject(this, &UBTTask_BossAttack::HandleAttackFinished);

	if (!AttackComponent->Attack())
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BTTask::BossAttack] AttackComponent->Attack() FAILED"));
		AttackComponent->OnAttackFinished().Remove(AttackFinishedHandle);
		AttackFinishedHandle.Reset();
		BossAttackComp.Reset();
		CachedOwnerComp.Reset();
		return EBTNodeResult::Failed;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BTTask::BossAttack] ExecuteTask OK — InProgress"));
	return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_BossAttack::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BTTask::BossAttack] AbortTask"));

	if (BossAttackComp.IsValid() && AttackFinishedHandle.IsValid())
	{
		BossAttackComp->OnAttackFinished().Remove(AttackFinishedHandle);
		AttackFinishedHandle.Reset();
	}

	BossAttackComp.Reset();
	CachedOwnerComp.Reset();
	return EBTNodeResult::Aborted;
}

void UBTTask_BossAttack::HandleAttackFinished(bool bSucceeded)
{
	UE_LOG(LogZeroGBoss, Log, TEXT("[BTTask::BossAttack] AttackFinished bSucceeded=%d"), bSucceeded);

	if (BossAttackComp.IsValid() && AttackFinishedHandle.IsValid())
	{
		BossAttackComp->OnAttackFinished().Remove(AttackFinishedHandle);
		AttackFinishedHandle.Reset();
	}

	if (UBehaviorTreeComponent* OwnerComp = CachedOwnerComp.Get())
	{
		FinishLatentTask(*OwnerComp, bSucceeded ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
	}

	BossAttackComp.Reset();
	CachedOwnerComp.Reset();
}
