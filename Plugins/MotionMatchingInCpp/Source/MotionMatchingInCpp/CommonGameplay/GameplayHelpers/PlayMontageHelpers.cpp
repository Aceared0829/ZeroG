// Fill out your copyright notice in the Description page of Project Settings.

#include "PlayMontageHelpers.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayMontageHelpers, Log, All);

UPlayMontageHelpers* UPlayMontageHelpers::Create(USkeletalMeshComponent* InSkeletalMeshComponent, UAnimMontage* InMontageToPlay)
{
	if (!IsValid(InSkeletalMeshComponent))
	{
		UE_LOG(LogPlayMontageHelpers, Warning, TEXT("CreatePlayMontageHelpers: SkeletalMeshComponent is null."));
		return nullptr;
	}

	if (!IsValid(InMontageToPlay))
	{
		UE_LOG(LogPlayMontageHelpers, Warning, TEXT("CreatePlayMontageHelpers: MontageToPlay is null."));
		return nullptr;
	}

	UPlayMontageHelpers* Helper = NewObject<UPlayMontageHelpers>(InSkeletalMeshComponent);
	Helper->CachedMesh = InSkeletalMeshComponent;
	Helper->CachedMontage = InMontageToPlay;
	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("CreatePlayMontageHelpers: Created. Helper=%s Mesh=%s Owner=%s Montage=%s State=%s"),
	       *GetNameSafe(Helper),
	       *GetNameSafe(InSkeletalMeshComponent),
	       *GetNameSafe(InSkeletalMeshComponent->GetOwner()),
	       *GetNameSafe(InMontageToPlay),
	       StateToString(Helper->State));

	return Helper;
}

void UPlayMontageHelpers::Play(float Rate, FName StartSection, float AnimRootMotionTranslationScale, float StartTimeSeconds, bool bStopOtherMontages)
{
	if (!CanTransitionTo(EPlayMontageHelperState::Starting))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("PlayMontage: Play rejected. CurrentState=%s Montage=%s"),
		       StateToString(State),
		       *GetNameSafe(CachedMontage));
		return;
	}

	TransitionTo(EPlayMontageHelperState::Starting, TEXT("Play requested"));

	if (!IsValid(CachedMesh) || !IsValid(CachedMontage))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("PlayMontage: Missing cached data. Mesh=%s Montage=%s"),
		       *GetNameSafe(CachedMesh),
		       *GetNameSafe(CachedMontage));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Failed, CachedMontage);
		TransitionTo(EPlayMontageHelperState::Failed, TEXT("Missing cached mesh or montage"));
		DestroyHelper();
		return;
	}

	CachedAnimInstance = CachedMesh->GetAnimInstance();
	if (!IsValid(CachedAnimInstance))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("PlayMontage: AnimInstance is null. Mesh=%s Owner=%s Montage=%s"),
		       *GetNameSafe(CachedMesh),
		       *GetNameSafe(CachedMesh->GetOwner()),
		       *GetNameSafe(CachedMontage));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Failed, CachedMontage);
		TransitionTo(EPlayMontageHelperState::Failed, TEXT("AnimInstance is invalid"));
		DestroyHelper();
		return;
	}

	CachedCharacter = Cast<ACharacter>(CachedMesh->GetOwner());
	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("PlayMontage: Begin. Mesh=%s Owner=%s AnimInstance=%s Montage=%s Rate=%.3f StartSection=%s RootMotionScale=%.3f StartTime=%.3f StopOther=%s"),
	       *GetNameSafe(CachedMesh),
	       *GetNameSafe(CachedMesh->GetOwner()),
	       *GetNameSafe(CachedAnimInstance),
	       *GetNameSafe(CachedMontage),
	       Rate,
	       *StartSection.ToString(),
	       AnimRootMotionTranslationScale,
	       StartTimeSeconds,
	       bStopOtherMontages ? TEXT("true") : TEXT("false"));

	UnbindDelegates();
	CachedAnimInstance->OnMontageStarted.AddDynamic(this, &UPlayMontageHelpers::OnMontageStartedCallback);

	const float PlayDuration = CachedAnimInstance->Montage_Play(
		CachedMontage,
		Rate,
		EMontagePlayReturnType::MontageLength,
		StartTimeSeconds,
		bStopOtherMontages);

	if (PlayDuration <= 0.f)
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("PlayMontage: Montage_Play failed. Montage=%s Rate=%.3f StartTime=%.3f StopOther=%s"),
		       *GetNameSafe(CachedMontage),
		       Rate,
		       StartTimeSeconds,
		       bStopOtherMontages ? TEXT("true") : TEXT("false"));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Failed, CachedMontage);
		TransitionTo(EPlayMontageHelperState::Failed, TEXT("Montage_Play returned zero duration"));
		DestroyHelper();
		return;
	}

	BindDelegates();
	TransitionTo(EPlayMontageHelperState::Playing, TEXT("Montage_Play succeeded"));
	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("PlayMontage: Montage_Play succeeded. Montage=%s Duration=%.3f"),
	       *GetNameSafe(CachedMontage),
	       PlayDuration);

	if (StartSection != NAME_None)
	{
		if (CachedMontage->IsValidSectionName(StartSection))
		{
			CachedAnimInstance->Montage_JumpToSection(StartSection, CachedMontage);
			UE_LOG(LogPlayMontageHelpers, Verbose,
			       TEXT("PlayMontage: Jumped to section. Montage=%s Section=%s"),
			       *GetNameSafe(CachedMontage),
			       *StartSection.ToString());
		}
		else
		{
			UE_LOG(LogPlayMontageHelpers, Warning,
			       TEXT("PlayMontage: StartSection is invalid. Montage=%s Section=%s"),
			       *GetNameSafe(CachedMontage),
			       *StartSection.ToString());
		}
	}

	if (!FMath::IsNearlyEqual(AnimRootMotionTranslationScale, 1.0f, KINDA_SMALL_NUMBER) && IsValid(CachedCharacter))
	{
		OriginalRootMotionTranslationScale = CachedCharacter->GetAnimRootMotionTranslationScale();
		CachedCharacter->SetAnimRootMotionTranslationScale(AnimRootMotionTranslationScale);
		bRootMotionTranslationScaleChanged = true;
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("PlayMontage: Root motion translation scale changed. Character=%s Original=%.3f New=%.3f"),
		       *GetNameSafe(CachedCharacter),
		       OriginalRootMotionTranslationScale,
		       AnimRootMotionTranslationScale);
	}
	else if (!FMath::IsNearlyEqual(AnimRootMotionTranslationScale, 1.0f, KINDA_SMALL_NUMBER))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("PlayMontage: Requested root motion scale %.3f but mesh owner is not a valid Character. Owner=%s"),
		       AnimRootMotionTranslationScale,
		       *GetNameSafe(CachedMesh->GetOwner()));
	}
}

void UPlayMontageHelpers::CancelMontage()
{
	if (State == EPlayMontageHelperState::BlendingOut)
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("CancelMontage: Ignored because montage is already in natural blend-out. Montage=%s State=%s"),
		       *GetNameSafe(CachedMontage),
		       StateToString(State));
		return;
	}

	if (IsTerminal())
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("CancelMontage: Ignored because helper is terminal. Montage=%s State=%s"),
		       *GetNameSafe(CachedMontage),
		       StateToString(State));
		return;
	}

	if (!CanTransitionTo(EPlayMontageHelperState::Cancelling))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("CancelMontage: Invalid cancellation state. State=%s Montage=%s"),
		       StateToString(State),
		       *GetNameSafe(CachedMontage));
		return;
	}

	TransitionTo(EPlayMontageHelperState::Cancelling, TEXT("CancelMontage requested"));
	BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Cancelled, CachedMontage);

	UnbindDelegates();

	if (IsValid(CachedAnimInstance) && IsValid(CachedMontage) && CachedAnimInstance->Montage_IsPlaying(CachedMontage))
	{
		CachedAnimInstance->Montage_Stop(0.2f, CachedMontage);
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("CancelMontage: Montage_Stop requested. Montage=%s BlendOut=0.200"),
		       *GetNameSafe(CachedMontage));
	}
	else
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("CancelMontage: Montage stop skipped. AnimInstance=%s Montage=%s State=%s"),
		       *GetNameSafe(CachedAnimInstance),
		       *GetNameSafe(CachedMontage),
		       StateToString(State));
	}

	DestroyHelper();
}

bool UPlayMontageHelpers::IsPlaying() const
{
	return State == EPlayMontageHelperState::Playing || State == EPlayMontageHelperState::BlendingOut;
}

bool UPlayMontageHelpers::IsActive() const
{
	return State == EPlayMontageHelperState::Starting ||
		State == EPlayMontageHelperState::Playing ||
		State == EPlayMontageHelperState::BlendingOut;
}

bool UPlayMontageHelpers::IsTerminal() const
{
	return State == EPlayMontageHelperState::Interrupted ||
		State == EPlayMontageHelperState::Cancelling ||
		State == EPlayMontageHelperState::Completed ||
		State == EPlayMontageHelperState::Failed ||
		State == EPlayMontageHelperState::Destroyed;
}

EPlayMontageHelperState UPlayMontageHelpers::GetState() const
{
	return State;
}

void UPlayMontageHelpers::BeginDestroy()
{
	UE_LOG(LogPlayMontageHelpers, VeryVerbose,
	       TEXT("BeginDestroy: Helper destroying. Montage=%s State=%s"),
	       *GetNameSafe(CachedMontage),
	       StateToString(State));
	UnbindDelegates();
	RestoreRootMotionTranslationScale();
	State = EPlayMontageHelperState::Destroyed;
	Super::BeginDestroy();
}

void UPlayMontageHelpers::OnMontageStartedCallback(UAnimMontage* Montage)
{
	if (State == EPlayMontageHelperState::Destroyed || !IsValid(Montage) || Montage != CachedMontage)
	{
		return;
	}

	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("OnMontageStartedCallback: Montage started. Montage=%s State=%s"),
	       *GetNameSafe(Montage),
	       StateToString(State));
	OnMontageStarted.Broadcast(Montage);
}

void UPlayMontageHelpers::OnMontageBlendedInCallback(UAnimMontage* Montage)
{
	if (State == EPlayMontageHelperState::Destroyed || !IsValid(Montage) || Montage != CachedMontage)
	{
		return;
	}

	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("OnMontageBlendedInCallback: Montage blended in. Montage=%s State=%s"),
	       *GetNameSafe(Montage),
	       StateToString(State));
	OnMontageBlendIn.Broadcast(Montage);
}

void UPlayMontageHelpers::OnMontageBlendingOutCallback(UAnimMontage* Montage, bool bInterrupted)
{
	if (State == EPlayMontageHelperState::Destroyed || !IsValid(Montage) || Montage != CachedMontage)
	{
		return;
	}

	if (bInterrupted)
	{
		TransitionTo(EPlayMontageHelperState::Interrupted, TEXT("Montage blending out interrupted"));
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("OnMontageBlendingOutCallback: Montage interrupted during blend out. Montage=%s"),
		       *GetNameSafe(Montage));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Interrupted, Montage);
		DestroyHelper();
		return;
	}

	TransitionTo(EPlayMontageHelperState::BlendingOut, TEXT("Montage natural blend-out started"));
	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("OnMontageBlendingOutCallback: Montage blending out. Montage=%s"),
	       *GetNameSafe(Montage));
	OnMontageBlendOut.Broadcast(Montage);
}

void UPlayMontageHelpers::OnMontageEndedCallback(UAnimMontage* Montage, bool bInterrupted)
{
	if (State == EPlayMontageHelperState::Destroyed || !IsValid(Montage) || Montage != CachedMontage)
	{
		return;
	}

	if (bInterrupted)
	{
		TransitionTo(EPlayMontageHelperState::Interrupted, TEXT("Montage ended interrupted"));
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("OnMontageEndedCallback: Montage ended interrupted. Montage=%s"),
		       *GetNameSafe(Montage));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Interrupted, Montage);
	}
	else
	{
		TransitionTo(EPlayMontageHelperState::Completed, TEXT("Montage ended completed"));
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("OnMontageEndedCallback: Montage completed. Montage=%s"),
		       *GetNameSafe(Montage));
		BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent::Completed, Montage);
	}

	DestroyHelper();
}

void UPlayMontageHelpers::BindDelegates()
{
	if (!IsValid(CachedAnimInstance) || !IsValid(CachedMontage))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("BindDelegates: Missing cached data. AnimInstance=%s Montage=%s State=%s"),
		       *GetNameSafe(CachedAnimInstance),
		       *GetNameSafe(CachedMontage),
		       StateToString(State));
		return;
	}

	FOnMontageBlendedInEnded BlendedInDelegate;
	BlendedInDelegate.BindUObject(this, &UPlayMontageHelpers::OnMontageBlendedInCallback);
	CachedAnimInstance->Montage_SetBlendedInDelegate(BlendedInDelegate, CachedMontage);

	FOnMontageBlendingOutStarted BlendingOutDelegate;
	BlendingOutDelegate.BindUObject(this, &UPlayMontageHelpers::OnMontageBlendingOutCallback);
	CachedAnimInstance->Montage_SetBlendingOutDelegate(BlendingOutDelegate, CachedMontage);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UPlayMontageHelpers::OnMontageEndedCallback);
	CachedAnimInstance->Montage_SetEndDelegate(EndDelegate, CachedMontage);
	UE_LOG(LogPlayMontageHelpers, VeryVerbose,
	       TEXT("BindDelegates: Bound montage delegates. Montage=%s AnimInstance=%s State=%s"),
	       *GetNameSafe(CachedMontage),
	       *GetNameSafe(CachedAnimInstance),
	       StateToString(State));
}

void UPlayMontageHelpers::UnbindDelegates()
{
	if (!IsValid(CachedAnimInstance))
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("UnbindDelegates: AnimInstance is null. Montage=%s State=%s"),
		       *GetNameSafe(CachedMontage),
		       StateToString(State));
		return;
	}

	CachedAnimInstance->OnMontageStarted.RemoveDynamic(this, &UPlayMontageHelpers::OnMontageStartedCallback);

	if (!IsValid(CachedMontage))
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("UnbindDelegates: Montage is null. AnimInstance=%s State=%s"),
		       *GetNameSafe(CachedAnimInstance),
		       StateToString(State));
		return;
	}

	FOnMontageBlendedInEnded EmptyBlendedInDelegate;
	CachedAnimInstance->Montage_SetBlendedInDelegate(EmptyBlendedInDelegate, CachedMontage);

	FOnMontageBlendingOutStarted EmptyBlendingOutDelegate;
	CachedAnimInstance->Montage_SetBlendingOutDelegate(EmptyBlendingOutDelegate, CachedMontage);

	FOnMontageEnded EmptyEndDelegate;
	CachedAnimInstance->Montage_SetEndDelegate(EmptyEndDelegate, CachedMontage);
	UE_LOG(LogPlayMontageHelpers, VeryVerbose,
	       TEXT("UnbindDelegates: Cleared montage delegates. Montage=%s AnimInstance=%s State=%s"),
	       *GetNameSafe(CachedMontage),
	       *GetNameSafe(CachedAnimInstance),
	       StateToString(State));
}

void UPlayMontageHelpers::DestroyHelper()
{
	if (State == EPlayMontageHelperState::Destroyed)
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose, TEXT("DestroyHelper: Already destroyed."));
		return;
	}

	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("DestroyHelper: Destroying helper. Montage=%s Mesh=%s AnimInstance=%s State=%s"),
	       *GetNameSafe(CachedMontage),
	       *GetNameSafe(CachedMesh),
	       *GetNameSafe(CachedAnimInstance),
	       StateToString(State));

	UnbindDelegates();
	RestoreRootMotionTranslationScale();

	CachedMesh = nullptr;
	CachedAnimInstance = nullptr;
	CachedMontage = nullptr;
	CachedCharacter = nullptr;

	TransitionTo(EPlayMontageHelperState::Destroyed, TEXT("DestroyHelper cleanup complete"));
}

void UPlayMontageHelpers::RestoreRootMotionTranslationScale()
{
	if (!bRootMotionTranslationScaleChanged)
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose, TEXT("RestoreRootMotionTranslationScale: No change to restore."));
		return;
	}

	if (IsValid(CachedCharacter))
	{
		CachedCharacter->SetAnimRootMotionTranslationScale(OriginalRootMotionTranslationScale);
		UE_LOG(LogPlayMontageHelpers, Verbose,
		       TEXT("RestoreRootMotionTranslationScale: Restored. Character=%s Scale=%.3f"),
		       *GetNameSafe(CachedCharacter),
		       OriginalRootMotionTranslationScale);
	}
	else
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("RestoreRootMotionTranslationScale: CachedCharacter is null; cannot restore scale %.3f."),
		       OriginalRootMotionTranslationScale);
	}

	bRootMotionTranslationScaleChanged = false;
}

bool UPlayMontageHelpers::CanTransitionTo(EPlayMontageHelperState NewState) const
{
	if (State == NewState)
	{
		return true;
	}

	switch (State)
	{
	case EPlayMontageHelperState::Created:
		return NewState == EPlayMontageHelperState::Starting ||
			NewState == EPlayMontageHelperState::Cancelling ||
			NewState == EPlayMontageHelperState::Failed ||
			NewState == EPlayMontageHelperState::Destroyed;
	case EPlayMontageHelperState::Starting:
		return NewState == EPlayMontageHelperState::Playing ||
			NewState == EPlayMontageHelperState::Cancelling ||
			NewState == EPlayMontageHelperState::Interrupted ||
			NewState == EPlayMontageHelperState::Failed ||
			NewState == EPlayMontageHelperState::Destroyed;
	case EPlayMontageHelperState::Playing:
		return NewState == EPlayMontageHelperState::BlendingOut ||
			NewState == EPlayMontageHelperState::Interrupted ||
			NewState == EPlayMontageHelperState::Cancelling ||
			NewState == EPlayMontageHelperState::Completed ||
			NewState == EPlayMontageHelperState::Destroyed;
	case EPlayMontageHelperState::BlendingOut:
		return NewState == EPlayMontageHelperState::Completed ||
			NewState == EPlayMontageHelperState::Interrupted ||
			NewState == EPlayMontageHelperState::Destroyed;
	case EPlayMontageHelperState::Interrupted:
	case EPlayMontageHelperState::Cancelling:
	case EPlayMontageHelperState::Completed:
	case EPlayMontageHelperState::Failed:
		return NewState == EPlayMontageHelperState::Destroyed;
	case EPlayMontageHelperState::Destroyed:
		return false;
	default:
		return false;
	}
}

void UPlayMontageHelpers::TransitionTo(EPlayMontageHelperState NewState, const TCHAR* Reason)
{
	if (State == NewState)
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("TransitionTo: State unchanged. State=%s Reason=%s Montage=%s"),
		       StateToString(State),
		       Reason ? Reason : TEXT("None"),
		       *GetNameSafe(CachedMontage));
		return;
	}

	if (!CanTransitionTo(NewState))
	{
		UE_LOG(LogPlayMontageHelpers, Warning,
		       TEXT("TransitionTo: Invalid transition. From=%s To=%s Reason=%s Montage=%s"),
		       StateToString(State),
		       StateToString(NewState),
		       Reason ? Reason : TEXT("None"),
		       *GetNameSafe(CachedMontage));
		return;
	}

	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("TransitionTo: %s -> %s. Reason=%s Montage=%s"),
	       StateToString(State),
	       StateToString(NewState),
	       Reason ? Reason : TEXT("None"),
	       *GetNameSafe(CachedMontage));
	State = NewState;
}

void UPlayMontageHelpers::BroadcastTerminalEvent(EPlayMontageHelperTerminalEvent Event, UAnimMontage* Montage)
{
	if (bHasBroadcastTerminalEvent)
	{
		UE_LOG(LogPlayMontageHelpers, VeryVerbose,
		       TEXT("BroadcastTerminalEvent: Ignored duplicate terminal event. Event=%s State=%s Montage=%s"),
		       TerminalEventToString(Event),
		       StateToString(State),
		       *GetNameSafe(Montage));
		return;
	}

	bHasBroadcastTerminalEvent = true;
	UE_LOG(LogPlayMontageHelpers, Verbose,
	       TEXT("BroadcastTerminalEvent: Event=%s State=%s Montage=%s"),
	       TerminalEventToString(Event),
	       StateToString(State),
	       *GetNameSafe(Montage));

	switch (Event)
	{
	case EPlayMontageHelperTerminalEvent::Completed:
		OnMontageCompleted.Broadcast(Montage);
		break;
	case EPlayMontageHelperTerminalEvent::Interrupted:
		OnMontageInterrupted.Broadcast(Montage);
		break;
	case EPlayMontageHelperTerminalEvent::Cancelled:
		OnMontageCancelled.Broadcast(Montage);
		break;
	case EPlayMontageHelperTerminalEvent::Failed:
		OnMontageFailed.Broadcast(Montage);
		break;
	default:
		break;
	}
}

const TCHAR* UPlayMontageHelpers::StateToString(EPlayMontageHelperState InState)
{
	switch (InState)
	{
	case EPlayMontageHelperState::Created:
		return TEXT("Created");
	case EPlayMontageHelperState::Starting:
		return TEXT("Starting");
	case EPlayMontageHelperState::Playing:
		return TEXT("Playing");
	case EPlayMontageHelperState::BlendingOut:
		return TEXT("BlendingOut");
	case EPlayMontageHelperState::Interrupted:
		return TEXT("Interrupted");
	case EPlayMontageHelperState::Cancelling:
		return TEXT("Cancelling");
	case EPlayMontageHelperState::Completed:
		return TEXT("Completed");
	case EPlayMontageHelperState::Failed:
		return TEXT("Failed");
	case EPlayMontageHelperState::Destroyed:
		return TEXT("Destroyed");
	default:
		return TEXT("Unknown");
	}
}

const TCHAR* UPlayMontageHelpers::TerminalEventToString(EPlayMontageHelperTerminalEvent Event)
{
	switch (Event)
	{
	case EPlayMontageHelperTerminalEvent::Completed:
		return TEXT("Completed");
	case EPlayMontageHelperTerminalEvent::Interrupted:
		return TEXT("Interrupted");
	case EPlayMontageHelperTerminalEvent::Cancelled:
		return TEXT("Cancelled");
	case EPlayMontageHelperTerminalEvent::Failed:
		return TEXT("Failed");
	default:
		return TEXT("Unknown");
	}
}
