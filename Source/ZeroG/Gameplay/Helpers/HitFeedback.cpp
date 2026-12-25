#include "HitFeedback.h"

#include "Camera/CameraShakeBase.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundCue.h"

void FHitFeedback::Preload(const FSounds& Sounds)
{
	TArray<FSoftObjectPath> Paths;
	for (const auto& Pair : Sounds)
	{
		if (!Pair.Value.IsNull()) Paths.AddUnique(Pair.Value.ToSoftObjectPath());
	}
	if (!Paths.IsEmpty())
	{
		PreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
	}
}

void FHitFeedback::Reset()
{
	PreloadHandle.Reset();
	NextShakeTime = 0.0;
}

void FHitFeedback::PlaySound(const UObject& Context, const FHitResult& Hit, EWeaponType Type, const FSounds& Sounds) const
{
	const AActor* Target = Hit.GetActor();
	if (!IsValid(Target) || Target->ActorHasTag(TEXT("NoStutter"))) return;
	const auto* Sound = Sounds.Find(Type);
	if (Sound && Sound->IsValid())
	{
		UGameplayStatics::PlaySoundAtLocation(&Context, Sound->Get(), Hit.ImpactPoint);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayHitSound: No hit sound found for weapon type %d"), int32(Type));
	}
}

void FHitFeedback::Shake(AController* Controller, TSubclassOf<UCameraShakeBase> ShakeClass, float Scale)
{
	APlayerController* Player = Cast<APlayerController>(Controller);
	if (!IsValid(Player) || !ShakeClass || Scale <= 0.f || !Player->GetWorld()) return;

	// Merge feedback for adjacent contacts in a single sweep.
	const double Now = Player->GetWorld()->GetTimeSeconds();
	if (Now < NextShakeTime) return;
	NextShakeTime = Now + 0.06;
	Player->ClientStartCameraShake(ShakeClass, Scale);
}
