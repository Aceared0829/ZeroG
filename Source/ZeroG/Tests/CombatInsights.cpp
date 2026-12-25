// Standalone editor-game profiling only. No automatic input or ticking in normal play.
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "ZeroG/Gameplay/Abilities/GameplayAbility_ComboLight.h"
#include "ZeroG/Gameplay/Actors/TestDamageActor.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::Profiling
{
static void Capture(const TCHAR* Phase)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("ZeroGProfileShots")))
	{
		FScreenshotRequest::RequestScreenshot(FString(TEXT("ZeroG-")) + Phase, false, true);
	}
}

enum class EPhase : uint8
{
	Spawn, Equip, Idle, Move, WarmUpCombat, Combat, Finish
};

static bool MoveToTarget(AZeroGCharacter& Hero, APlayerController& PC)
{
	// Pick a stable target by location rather than level streaming order.
	ATestDamageActor* Target = nullptr;
	for (TActorIterator<ATestDamageActor> It(Hero.GetWorld()); It; ++It)
	{
		const FVector Location = It->GetActorLocation();
		if (!Target || Location.Y > Target->GetActorLocation().Y ||
			(Location.Y == Target->GetActorLocation().Y && Location.X > Target->GetActorLocation().X))
		{
			Target = *It;
		}
	}
	const FRotator Facing(0, 180, 0);
	if (!Target || !Hero.TeleportTo(Target->GetActorLocation() + FVector(180, 0, 180), Facing))
	{
		return false;
	}
	PC.SetControlRotation(Facing);
	return true;
}

static bool TryLightAttack(AZeroGCharacter& Hero)
{
	UAbilitySystemComponent* ASC = Hero.GetAbilitySystemComponent();
	if (!ASC) return false;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA<UGameplayAbility_ComboLight>())
		{
			const FGameplayAbilitySpecHandle Handle = Spec.Handle;
			return ASC->TryActivateAbility(Handle);
		}
	}
	return false;
}

static void Run(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
		!FParse::Param(FCommandLine::Get(), TEXT("ZeroGProfile")))
	{
		return;
	}

	FTSTicker::GetCoreTicker().AddTicker(TEXT("ZeroGCombatProfile"), 0.f,
		[WeakWorld = MakeWeakObjectPtr(World), Time = 0.0, Start = 0.0, Phase = EPhase::Spawn,
		 NextAttack = 0.0, Attacks = 0, Frames = 0](float) mutable
	{
		UWorld* Game = WeakWorld.Get();
		if (!Game) return false;
		APlayerController* PC = Game->GetFirstPlayerController();
		AZeroGCharacter* Hero = PC ? Cast<AZeroGCharacter>(PC->GetPawn()) : nullptr;
		// With -Deterministic the same inputs land on the same simulation frames.
		// Real frame cost comes from Insights timestamps, never from this clock.
		Time += FApp::GetDeltaTime();
		const double Now = Time;
		const double Elapsed = Now - Start;
		if (!Hero || !Hero->WeaponComp || !Hero->WeaponComp->FirstWeapon)
		{
			if (Elapsed < 20.0) return true;
			UE_LOG(LogTemp, Error, TEXT("ZeroGProfile: player or weapon missing"));
			FPlatformMisc::RequestExit(false);
			return false;
		}

		++Frames;
		auto Advance = [&](EPhase Next)
		{
			UE_LOG(LogTemp, Display, TEXT("ZeroGProfile phase=%d frames=%d seconds=%.4f attacks=%d position=%s"),
				static_cast<int32>(Phase), Frames, Elapsed, Attacks, *Hero->GetActorLocation().ToString());
			Phase = Next;
			Start = Now;
			Frames = 0;
		};
		switch (Phase)
		{
		case EPhase::Spawn:
			if (Elapsed > 3.0)
			{
				if (UGameViewportClient* Viewport = Game->GetGameViewport())
				{
					FVector2D Size;
					Viewport->GetViewportSize(Size);
					UE_LOG(LogTemp, Display, TEXT("ZeroGProfile viewport=%s"), *Size.ToString());
				}
				Hero->WeaponComp->EquipWeaponToHand(true);
				Advance(EPhase::Equip);
			}
			break;
		case EPhase::Equip:
			if (Frames == 200) Capture(TEXT("Idle"));
			if (Elapsed > 5.0)
			{
				if (!Hero->WeaponComp->CurrentWeapon)
				{
					UE_LOG(LogTemp, Error, TEXT("ZeroGProfile: equip failed"));
					FPlatformMisc::RequestExit(false);
					return false;
				}
				Advance(EPhase::Idle);
				TRACE_BEGIN_REGION(TEXT("ZGIdle"));
			}
			break;
		case EPhase::Idle:
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(ZGIdleSample);
			if (Elapsed > 5.0)
			{
				TRACE_END_REGION(TEXT("ZGIdle"));
				Advance(EPhase::Move);
				TRACE_BEGIN_REGION(TEXT("ZGMove"));
			}
			break;
		}
		case EPhase::Move:
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(ZGMoveSample);
			Hero->AddMovementInput(FVector::RightVector, Elapsed < 2.5 ? 1.f : -1.f, true);
			if (Elapsed > 5.0)
			{
				TRACE_END_REGION(TEXT("ZGMove"));
				if (!MoveToTarget(*Hero, *PC))
				{
					UE_LOG(LogTemp, Error, TEXT("ZeroGProfile: could not reach a test target"));
					FPlatformMisc::RequestExit(false);
					return false;
				}
				Advance(EPhase::WarmUpCombat);
			}
			break;
		}
		case EPhase::WarmUpCombat:
		case EPhase::Combat:
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(ZGCombatSample);
			if (Now >= NextAttack)
			{
				NextAttack = Now + 0.35;
				if (TryLightAttack(*Hero)) ++Attacks;
			}
			if (Phase == EPhase::WarmUpCombat && Elapsed > 4.0)
			{
				Advance(EPhase::Combat);
				Attacks = 0;
				TRACE_BEGIN_REGION(TEXT("ZGCombat"));
			}
			else if (Phase == EPhase::Combat && Elapsed > 9.0)
			{
				TRACE_END_REGION(TEXT("ZGCombat"));
				Capture(TEXT("Combat"));
				if (Attacks == 0)
				{
					UE_LOG(LogTemp, Error, TEXT("ZeroGProfile: no successful attacks"));
				}
				Advance(EPhase::Finish);
			}
			break;
		}
		case EPhase::Finish:
			if (Elapsed > 1.0)
			{
				FPlatformMisc::RequestExit(false);
				return false;
			}
		}
		return true;
	});
}

static FAutoConsoleCommandWithWorld ProfileCombat(TEXT("ZeroG.ProfileCombat"),
	TEXT("Run MainMap idle, movement and attack profiling phases and exit. Requires -game -ZeroGProfile."),
	FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
