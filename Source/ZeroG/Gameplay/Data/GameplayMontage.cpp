// Fill out your copyright notice in the Description page of Project Settings.

#include "GameplayMontage.h"

UGameplayMontage::UGameplayMontage()
{
}

void UGameplayMontage::AddMotionWarp_Implementation(AActor* OwnerActor)
{
}

void UGameplayMontage::RemoveMotionWarp_Implementation(AActor* OwnerActor)
{
}

FMontagePlayData UGameplayMontage::ResolveMontagePlayData() const
{
	return MontagePlayDataSoftRefToHardRef(MontagePlayData);
}
