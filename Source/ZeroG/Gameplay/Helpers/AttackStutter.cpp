#include "AttackStutter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "ZeroG/Gameplay/Data/MontageData.h"

void FAttackStutter::Apply(ACharacter& Owner, const FHitResult& Hit, const FAttackStutterSettings& Settings)
{
	const AActor* Target = Hit.GetActor();
	if ((Target && Target->ActorHasTag(TEXT("NoStutter"))) ||
		!FMath::IsFinite(Settings.MontageStutterDuration) || Settings.MontageStutterDuration <= 0.f ||
		!FMath::IsFinite(Settings.MontageStutterPlayRate))
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Owner.GetMesh();
	UAnimInstance* Anim = IsValid(Mesh) ? Mesh->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = IsValid(Anim) ? Anim->GetCurrentActiveMontage() : nullptr;
	FAnimMontageInstance* Playback = Montage ? Anim->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Playback || (Owner.GetWorldTimerManager().TimerExists(Timer) &&
		Matches(Animation.Get(), PlaybackId, Anim, Playback->GetInstanceID())))
	{
		return;
	}

	Cancel(Owner);
	Animation = Anim;
	PlaybackId = Playback->GetInstanceID();
	OriginalRate = Playback->GetPlayRate();
	AppliedRate = Settings.MontageStutterPlayRate;
	Playback->SetPlayRate(AppliedRate);

	// Only retain weak references. Replaying the same asset creates a different playback ID.
	auto Restore = FTimerDelegate::CreateWeakLambda(&Owner,
		[WeakOwner = MakeWeakObjectPtr(&Owner), Snapshot = *this]()
		{
			if (ACharacter* Character = WeakOwner.Get())
			{
				Snapshot.RestoreRate(*Character);
			}
		});
	Owner.GetWorldTimerManager().SetTimer(Timer, Restore, Settings.MontageStutterDuration, false);
}

void FAttackStutter::Cancel(ACharacter& Owner)
{
	if (Owner.GetWorldTimerManager().TimerExists(Timer))
	{
		Owner.GetWorldTimerManager().ClearTimer(Timer);
		RestoreRate(Owner);
	}
	Animation.Reset();
	PlaybackId = INDEX_NONE;
}

void FAttackStutter::RestoreRate(ACharacter& Owner) const
{
	USkeletalMeshComponent* Mesh = Owner.GetMesh();
	UAnimInstance* Anim = Animation.Get();
	if (Anim && IsValid(Mesh))
	{
		FAnimMontageInstance* Playback = Anim->GetMontageInstanceForID(PlaybackId);
		if (Playback && Matches(Anim, PlaybackId, Mesh->GetAnimInstance(), Playback->GetInstanceID()) &&
			Playback->IsActive() && Playback->GetPlayRate() == AppliedRate)
		{
			Playback->SetPlayRate(OriginalRate);
		}
	}
}
