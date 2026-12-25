#pragma once

#include "CoreMinimal.h"

class AController;
class UCameraShakeBase;
class USoundCue;
enum class EWeaponType : uint8;
struct FHitResult;
struct FStreamableHandle;

// Per-avatar presentation state. Damage resolution stays on the authority.
class FHitFeedback
{
public:
	using FSounds = TMap<EWeaponType, TSoftObjectPtr<USoundCue>>;
	void Preload(const FSounds& Sounds);
	void Reset();
	void PlaySound(const UObject& Context, const FHitResult& Hit, EWeaponType Type, const FSounds& Sounds) const;
	void Shake(AController* Controller, TSubclassOf<UCameraShakeBase> ShakeClass, float Scale);

private:
	TSharedPtr<FStreamableHandle> PreloadHandle;
	double NextShakeTime = 0.0;
};
