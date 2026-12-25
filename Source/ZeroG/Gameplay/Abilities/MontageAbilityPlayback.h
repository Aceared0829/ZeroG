#pragma once

#include "Abilities/GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "ZeroG/Gameplay/Data/MontageData.h"

// Keep each ability's reflected events and delegate types on their original class.
struct FZeroGMontagePlayback
{
	template<typename TAbility, typename TPrepare>
	static bool Start(TAbility& Ability, const FMontagePlayData Data, TPrepare Prepare)
	{
		const auto* Info = Ability.GetCurrentActorInfo();
		ACharacter* Avatar = Info ? Cast<ACharacter>(Info->AvatarActor.Get()) : nullptr;
		if (!Ability.IsActive()) return false;
		UAnimInstance* Anim = IsValid(Avatar) ? Info->GetAnimInstance() : nullptr;
		if (!Anim && IsValid(Avatar) && Avatar->GetMesh())
		{
			Anim = Avatar->GetMesh()->GetAnimInstance();
		}

		const uint64 Serial = Ability.PlaybackSerial;
		if (!IsValid(Anim) || !IsValid(Data.MontageToPlay) ||
			!Ability.CommitAbility(Ability.CurrentSpecHandle, Info, Ability.CurrentActivationInfo))
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: invalid montage, missing animation instance or commit failed"), *Ability.GetName());
			if (Serial == Ability.PlaybackSerial && Ability.IsActive())
			{
				Ability.EndAbility(Ability.CurrentSpecHandle, Info, Ability.CurrentActivationInfo, true, false);
			}
			return false;
		}
		if (Serial != Ability.PlaybackSerial || !Ability.IsActive()) return false;

		auto* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			&Ability, Data.TaskInstanceName, Data.MontageToPlay, Data.Rate, Data.StartSection,
			Data.bStopWhenAbilityEnds, Data.AnimRootMotionTranslationScale, Data.StartTimeSeconds,
			Data.bAllowInterruptAfterBlendOut);
		if (!Task)
		{
			Ability.EndAbility(Ability.CurrentSpecHandle, Info, Ability.CurrentActivationInfo, true, false);
			return false;
		}

		Ability.PlaybackTask = Task;
		Task->OnInterrupted.AddDynamic(&Ability, &TAbility::OnMontageInterrupted);
		Task->OnCancelled.AddDynamic(&Ability, &TAbility::OnMontageCancelled);
		Task->OnCompleted.AddDynamic(&Ability, &TAbility::OnMontageComplete);
		Prepare(Avatar);
		if (Serial != Ability.PlaybackSerial || !Ability.IsActive()) return false;
		Task->ReadyForActivation();
		// Both Blueprint callbacks and task activation may synchronously end or retrigger.
		if (Serial != Ability.PlaybackSerial || !Ability.IsActive()) return false;
		if (!IsValid(Anim) || !Anim->Montage_IsPlaying(Data.MontageToPlay))
		{
			Ability.EndAbility(Ability.CurrentSpecHandle, Info, Ability.CurrentActivationInfo, true, true);
			return false;
		}
		return true;
	}

	template<typename TAbility, typename TDelegate>
	static void Finish(TAbility& Ability, TDelegate& Event, bool bCancelled)
	{
		const uint64 Serial = Ability.PlaybackSerial;
		Event.Broadcast();
		if (Serial == Ability.PlaybackSerial && Ability.IsActive())
		{
			Ability.EndAbility(Ability.CurrentSpecHandle, Ability.CurrentActorInfo,
				Ability.CurrentActivationInfo, true, bCancelled);
		}
	}

	template<typename TAbility>
	static bool Detach(TAbility& Ability)
	{
		++Ability.PlaybackSerial;
		const bool bPrepared = !Ability.PlaybackTask.IsExplicitlyNull();
		if (auto* Task = Ability.PlaybackTask.Get())
		{
			Task->OnInterrupted.RemoveAll(&Ability);
			Task->OnCancelled.RemoveAll(&Ability);
			Task->OnCompleted.RemoveAll(&Ability);
		}
		Ability.PlaybackTask.Reset();
		// GAS owns task destruction and honors bStopWhenAbilityEnds.
		return bPrepared;
	}
};
