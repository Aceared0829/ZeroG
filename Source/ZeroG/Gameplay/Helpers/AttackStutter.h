#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"

struct FHitResult;
class ACharacter;
class UAnimInstance;
struct FAttackStutterSettings;

struct FAttackStutter
{
	void Apply(ACharacter& Owner, const FHitResult& Hit, const FAttackStutterSettings& Settings);
	void Cancel(ACharacter& Owner);

	static bool Matches(const UAnimInstance* Original, int32 OriginalId, const UAnimInstance* Current, int32 CurrentId)
	{
		return Original && Original == Current && OriginalId != INDEX_NONE && OriginalId == CurrentId;
	}

private:
	void RestoreRate(ACharacter& Owner) const;
	FTimerHandle Timer;
	TWeakObjectPtr<UAnimInstance> Animation;
	int32 PlaybackId = INDEX_NONE;
	float OriginalRate = 1.f;
	float AppliedRate = 1.f;
};
