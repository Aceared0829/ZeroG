#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ZeroG/Gameplay/Abilities/GameplayAbility_ComboLight.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::CombatNetworkTest
{
// Files synchronize the two loopback processes only. Hits travel via GAS and HP via attribute replication.
struct FRun : TSharedFromThis<FRun>
{
	FString Dir;
	int32 Swing = 1;
	int32 Drops = 0;
	int32 Reports = 0;
	float Before = 0;
	float After = 0;
	bool Started = false;
	bool Sent = false;
	bool Settled = false;
	FGameplayAbilitySpecHandle Handle;
	FPredictionKey PreviousKey;
	FDelegateHandle Listener;

	FString Path(const TCHAR* Stage) const
	{
		return Dir / FString::Printf(TEXT("%d-%s"), Swing, Stage);
	}

	void Signal(const TCHAR* Stage, float Value = 1) const
	{
		if (!FPaths::FileExists(Path(Stage)))
			FFileHelper::SaveStringToFile(FString::SanitizeFloat(Value), *Path(Stage));
	}

	bool Received(const TCHAR* Stage, float Value = 1) const
	{
		FString Data;
		return FFileHelper::LoadFileToString(Data, *Path(Stage)) && !Data.IsEmpty()
			&& FMath::IsNearlyEqual(FCString::Atof(*Data), Value, 0.001f);
	}

	bool Finish(const TCHAR* Error = nullptr) const
	{
		if (Error)
		{
			UE_LOG(LogTemp, Error, TEXT("COMBATNET FAIL swing=%d drops=%d reports=%d %s"), Swing, Drops, Reports, Error);
		}
		else
		{
			UE_LOG(LogTemp, Display, TEXT("COMBATNET PASS"));
		}
		FPlatformMisc::RequestExit(false);
		return false;
	}

	const bool Natural = FParse::Param(FCommandLine::Get(), TEXT("CombatNaturalWindow"));
	int32 Ticks = 0;
	bool Tick()
	{
		if (!ServerRun && Swing == 2 && Settled && Received(TEXT("done"))) return Finish();
		UWorld* World = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game) World = Context.World();
		}
		if (!World || !World->HasBegunPlay() || World->GetNetMode() == NM_Standalone) return true;
		const bool Server = World->GetNetMode() == NM_ListenServer;
		ServerRun = Server;
		if (++Ticks > 6000) return Finish(TEXT("timed out waiting for fixture or peer"));
		AZeroGCharacter* Hero = nullptr;
		AZeroGCharacter* Victim = nullptr;
		for (TActorIterator<AZeroGCharacter> It(World); It; ++It)
		{
			if (!It->GetPlayerState()) continue;
			if (It->IsLocallyControlled() == Server) Victim = *It;
			else Hero = *It;
		}
		if (Ticks % 300 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("COMBATNET wait hero=%s victim=%s handle=%d started=%d sent=%d"),
				*GetNameSafe(Hero), *GetNameSafe(Victim), Handle.IsValid(), Started, Sent);
		}
		if (!Hero || !Victim || !Hero->ComboComp || !Hero->WeaponComp || !Hero->WeaponComp->FirstWeapon) return true;
		if (!Hero->WeaponComp->CurrentWeapon)
		{
			if (!Hero->WeaponComp->CommitWeaponChange(Hero->WeaponComp->FirstWeapon)) return Finish(TEXT("equip failed"));
			UE_LOG(LogTemp, Display, TEXT("COMBATNET equipped primary weapon"));
		}
		if (Hero->ComboComp->LightAttackMontagesCurrentToPlay.IsEmpty()) return true;
		auto* ASC = Hero->GetAbilitySystemComponent();
		auto* Target = Victim->GetAbilitySystemComponent();
		const auto Health = UAttributeSet_PlayerState::GetCurrentHealthAttribute();
		if (!ASC || !Target || !Target->HasAttributeSetForAttribute(Health)) return true;
		const auto HP = [=]() { return Target->GetNumericAttribute(Health); };
		if (Ticks % 300 == 0) UE_LOG(LogTemp, Display, TEXT("COMBATNET HP=%f"), HP());
		if (!Handle.IsValid())
		{
			// Apply the fixture only after both avatars have initialized their attributes.
			if (Server && !Received(TEXT("ready"))) return true;
			for (const auto& Candidate : ASC->GetActivatableAbilities())
			{
				if (IsValid(Candidate.Ability) && Candidate.Ability->IsA<UGameplayAbility_ComboLight>())
				{
					Handle = Candidate.Handle;
					break;
				}
			}
			if (!Handle.IsValid()) return true;
			if (!Server) Signal(TEXT("ready"));
			if (Server)
			{
				Target->SetNumericAttributeBase(UAttributeSet_PlayerState::GetMaxHealthAttribute(), 100000.f);
				Target->SetNumericAttributeBase(Health, 100000.f);
				Target->GetOwner()->ForceNetUpdate();
				Target->GetGameplayAttributeValueChangeDelegate(Health).AddSPLambda(this, [this](const FOnAttributeChangeData& Change)
				{
					if (Change.NewValue < Change.OldValue) ++Drops;
				});
			}
		}
		auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
		if (!Spec) return Finish(TEXT("light attack spec lost"));
		FHitResult Hit(Victim, Victim->GetCapsuleComponent(), Victim->GetActorLocation(), FVector::UpVector);
		Hit.bBlockingHit = true;
		if (!Started)
		{
			if (Spec->IsActive()) return true;
			if (Server)
			{
				Before = HP();
				Signal(TEXT("start"), Before);
			}
			else
			{
				if (!Received(TEXT("start"), HP())) return true;
				if (Hero->GetLocalRole() != ROLE_AutonomousProxy || !ASC->TryActivateAbility(Handle, false))
					return Finish(TEXT("client light attack activation failed"));
			}
			Started = true;
			return true;
		}
		if (!Sent)
		{
			if (!Server)
			{
				if (!Natural && !Received(TEXT("report"))) return true;
				if (!Spec->IsActive()) return Finish(TEXT("client attack ended before report"));
				auto* Ability = Spec->GetPrimaryInstance();
				if (!Ability) return Finish(TEXT("missing predicted instance"));
				const auto Key = Ability->GetCurrentActivationInfo().GetActivationPredictionKey();
				if (!Key.IsValidKey() || Key == PreviousKey || (!Natural && !Received(TEXT("key"), Key.Current)))
					return Finish(TEXT("activation prediction key mismatch"));
				if (Natural && !Hero->WeaponComp->bIsDoingWeaponTrace) return true;
				if (Natural) UE_LOG(LogTemp, Display, TEXT("COMBATNET notify swing=%d"), Swing);
				PreviousKey = Key;
				if (!Natural) Hero->BeginHitWindow(Hero);
				UE_LOG(LogTemp, Display, TEXT("COMBATNET send swing=%d activation=%d"), Swing, Key.Current);
				Hero->ReportHitToServer(Hit);
				if (!Natural) Hero->EndHitWindow(Hero);
			}
			else
			{
				if (!Spec->IsActive()) return true;
				auto* Ability = Spec->GetPrimaryInstance();
				if (!Ability) return Finish(TEXT("missing attack instance"));
				const auto Key = Ability->GetCurrentActivationInfo().GetActivationPredictionKey();
				if (!Key.IsValidKey() || Key == PreviousKey) return Finish(TEXT("expected fresh prediction key"));
				if (Natural && !Hero->WeaponComp->bIsDoingWeaponTrace) return true;
				if (Natural) UE_LOG(LogTemp, Display, TEXT("COMBATNET notify swing=%d"), Swing);
				PreviousKey = Key;
				Listener = ASC->AbilityTargetDataSetDelegate(Handle, Key).AddSPLambda(this,
					[this](const FGameplayAbilityTargetDataHandle&, FGameplayTag Tag)
					{
						if (Tag == FComboGameplayTag::TAG_TargetData_Hit) ++Reports;
					});
				// Exclude natural sweeps so only the injected hits can damage the host.
				Victim->GetCharacterMovement()->DisableMovement();
				Victim->SetActorEnableCollision(false);
				if (!Natural) Hero->BeginHitWindow(Hero);
				Victim->Tags.AddUnique(TEXT("Enemy"));
				Victim->SetActorLocation(Hero->GetActorLocation() - Hero->GetActorForwardVector() * 115.f,
					false, nullptr, ETeleportType::TeleportPhysics);
				if (!Hero->ValidateReceivedHit(Hit)) return Finish(TEXT("fixture failed server validation"));
				if (Swing == 1)
				{
					Hero->HandleTraceHitCombined(Hit);
					if (Drops != 1 || HP() >= Before) return Finish(TEXT("local hit did not damage once"));
				}
				UE_LOG(LogTemp, Display, TEXT("COMBATNET swing=%d activation=%d first=%s"), Swing,
					Key.Current, Swing == 1 ? TEXT("local") : TEXT("TargetData"));
				if (!Natural)
				{
					Signal(TEXT("key"), Key.Current);
					Signal(TEXT("report"));
				}
			}
			Sent = true;
			return true;
		}
		if (Server)
		{
			if (Drops > Swing || Reports > Swing) return Finish(TEXT("duplicate damage or report"));
			if (!Settled)
			{
				if (!Spec->IsActive()) return Finish(TEXT("attack ended before TargetData"));
				if (Reports < Swing) return true;
				ASC->AbilityTargetDataSetDelegate(Handle, PreviousKey).Remove(Listener);
				if (Drops != Swing || HP() >= Before || HP() <= 0) return Finish(TEXT("wrong authoritative damage"));
				After = HP();
				if (Swing == 2) Hero->HandleTraceHitCombined(Hit);
				if (!Natural) Hero->EndHitWindow(Hero);
				Victim->Tags.Remove(TEXT("Enemy"));
				Settled = true;
			}
			if (Drops != Swing || HP() != After) return Finish(TEXT("second entry changed health"));
			if (Spec->IsActive()) return true;
			Signal(TEXT("health"), After);
			if (!Received(TEXT("ack"))) return true;
			Signal(TEXT("done"));
			UE_LOG(LogTemp, Display, TEXT("COMBATNET swing=%d hp=%f->%f drops=%d reports=%d"), Swing, Before, After, Drops, Reports);
		}
		else
		{
			if (Spec->IsActive() || !Received(TEXT("health"), HP())) return true;
			if (!Settled)
			{
				UE_LOG(LogTemp, Display, TEXT("COMBATNET swing=%d replicated=%f"), Swing, HP());
				Signal(TEXT("ack"));
				Settled = true;
			}
			if (!Received(TEXT("done"))) return true;
		}
		if (Swing == 2) return Finish();
		++Swing;
		Started = Sent = Settled = false;
		return true;
	}
	bool ServerRun = false;
};

static void Run()
{
	auto State = MakeShared<FRun>();
	if (!IsRunningGame() || !FParse::Value(FCommandLine::Get(), TEXT("CombatNetDir="), State->Dir)) return;
	FTSTicker::GetCoreTicker().AddTicker(TEXT("CombatNetworkTest"), .01f, [State](float) { return State->Tick(); });
}
static FAutoConsoleCommand Command(TEXT("ZeroG.TestCombatNetwork"), TEXT("Listen server ordinary hit regression"),
	FConsoleCommandDelegate::CreateStatic(&Run));
}
#endif
