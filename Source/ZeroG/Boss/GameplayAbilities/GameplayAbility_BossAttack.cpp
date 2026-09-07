// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_BossAttack.h"

#include "ZeroG/Boss/BossAttackInterface.h"
#include "ZeroG/Boss/Components/BossAttackComponent.h"
#include "ZeroG/Boss/LogZeroGBoss.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"

namespace
{
	void NotifyBossAttackFinished(UGameplayAbility_BossAttack* Ability, bool bSucceeded)
	{
		if (!Ability)
		{
			return;
		}

		AActor* AvatarActor = Ability->GetAvatarActorFromActorInfo();
		if (!IsValid(AvatarActor))
		{
			return;
		}
		
		if (AvatarActor->GetClass()->ImplementsInterface(UBossAttackInterface::StaticClass()))
		{
			if (UBossAttackComponent* AttackComponent = IBossAttackInterface::Execute_GetBossAttackComponent(AvatarActor))
			{
				AttackComponent->NotifyAttackFinished(bSucceeded);
			}
		}
	}
}

bool UGameplayAbility_BossAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                     const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                     const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		UE_LOG(LogZeroGBoss, Verbose, TEXT("[BossGA::CanActivate] Super returned false"));
		return false;
	}

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::CanActivate] OK"));
	return true;
}

void UGameplayAbility_BossAttack::SelectMontageToPlay_Implementation()
{
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor||!AvatarActor->GetClass()->ImplementsInterface(UBossAttackInterface::StaticClass()))
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossGA::Select] AvatarActor invalid or missing IBossAttackInterface"));
		return;
	}
	BossAttackComp = IBossAttackInterface::Execute_GetBossAttackComponent(AvatarActor);
	if (!BossAttackComp.IsValid())
	{
		UE_LOG(LogZeroGBoss, Warning, TEXT("[BossGA::Select] BossAttackComp invalid"));
		return;
	}
	GameplayMontage = BossAttackComp->GetRandomBossAttackMontage();

	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::Select] Montage=%s"), GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
}

void UGameplayAbility_BossAttack::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::OnStarted] montage playing"));
}

void UGameplayAbility_BossAttack::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::OnComplete]"));
	NotifyBossAttackFinished(this, true);
}

void UGameplayAbility_BossAttack::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::OnCancelled]"));
	NotifyBossAttackFinished(this, false);
}

void UGameplayAbility_BossAttack::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
	UE_LOG(LogZeroGBoss, Log, TEXT("[BossGA::OnInterrupted]"));
	NotifyBossAttackFinished(this, false);
}
