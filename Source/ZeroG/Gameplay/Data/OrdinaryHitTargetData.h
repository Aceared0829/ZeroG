#pragma once

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "OrdinaryHitTargetData.generated.h"

USTRUCT()
struct FGameplayAbilityTargetData_OrdinaryHit : public FGameplayAbilityTargetData_SingleTargetHit
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 Segment = 0;

	// A reused ability instance may still receive a prior activation's delegate.
	UPROPERTY()
	int16 ActivationKey = 0;

	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }

	bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
	{
		const bool bMapped = FGameplayAbilityTargetData_SingleTargetHit::NetSerialize(Ar, Map, bOutSuccess);
		Ar << Segment << ActivationKey;
		bOutSuccess = bOutSuccess && !Ar.IsError();
		return bMapped;
	}
};

template<>
struct TStructOpsTypeTraits<FGameplayAbilityTargetData_OrdinaryHit>
	: TStructOpsTypeTraitsBase2<FGameplayAbilityTargetData_OrdinaryHit>
{
	enum { WithNetSerializer = true, WithCopy = true };
};
