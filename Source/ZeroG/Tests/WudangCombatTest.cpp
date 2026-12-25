#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Containers/Ticker.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "ZeroG/Gameplay/Actors/TestDamageActor.h"
#include "ZeroG/Gameplay/Actors/SwordQiProjectile.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Player/ZeroGCharacter.h"

namespace ZeroG::WudangTest
{
static void Run(UWorld* World)
{
	if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
		!FParse::Param(FCommandLine::Get(), TEXT("WudangTest"))) return;

	FString CaptureDir;
	FParse::Value(FCommandLine::Get(), TEXT("WudangCapture="), CaptureDir);
	const bool bSwap = FParse::Param(FCommandLine::Get(), TEXT("GreatSwordSwitchTest"));
	const bool bChain = FParse::Param(FCommandLine::Get(), TEXT("WudangChain"));
	const bool bRangeTest = bChain || FParse::Param(FCommandLine::Get(), TEXT("WudangRange"));
	FTSTicker::GetCoreTicker().AddTicker(TEXT("WudangCombatTest"), 0.f,
		[WeakWorld = MakeWeakObjectPtr(World), Frame = 0, Last = FString(), Hits = TSet<FString>(), DamageCounts = TMap<FString,int32>(),
		 bRangeTest, bChain, bSwap, Launches = TMap<FString, int32>(), Seen = TSet<TWeakObjectPtr<ASwordQiProjectile>>(), FlightShots = TSet<FString>(), WallDissolveFrames = 0, OriginalTargetLocation = FVector::ZeroVector,
		 TestTarget = TWeakObjectPtr<ATestDamageActor>(), Failed = false, WaitFrames = 0, CaptureDir, ShotFrame = 0, ShotName = FString(), Health = TMap<TWeakObjectPtr<ATestDamageActor>, float>()](float) mutable
	{
		UWorld* Game = WeakWorld.Get();
		if (!Game) return false;
		APlayerController* PC = Game->GetFirstPlayerController();
		AZeroGCharacter* Hero = PC ? Cast<AZeroGCharacter>(PC->GetPawn()) : nullptr;
		if (!Hero || !Hero->WeaponComp->SecondWeapon || !Hero->GetAbilitySystemComponent())
		{
			if (++WaitFrames < 1200) return true;
			UE_LOG(LogTemp, Error, TEXT("WUTEST failed to spawn player or weapons"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		++Frame;
		auto* ASC = Hero->GetAbilitySystemComponent();
		auto* Weapons = Hero->WeaponComp.Get();
		const FString Name = GetNameSafe(ASC->GetCurrentMontage());
		if (Name != Last || Frame % 60 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("WUTEST frame=%d weapon=%s montage=%s count=%d window=%d process=%d cd=%d"), Frame,
				*GetNameSafe(Weapons->CurrentWeapon), *Name, Hero->ComboComp->KongFuAttackCount,
				ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackWindow),
				ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackProcessCDTag),
				ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackRealCDTag));
			Last = Name;
		}
		if (Frame == 1)
		{
			for (TActorIterator<ATestDamageActor> It(Game); It; ++It)
			{
				Health.Add(*It, It->AttributeSet_ZeroGPlayer->GetCurrentHealth());
			}
		}
		for (auto& Pair : Health)
		{
			if (!Pair.Key.IsValid()) continue;
			const float Value = Pair.Key->AttributeSet_ZeroGPlayer->GetCurrentHealth();
			if (Value < Pair.Value)
			{
				const double Distance = FVector::DistXY(Hero->GetActorLocation(), Pair.Key->GetActorLocation());
				UE_LOG(LogTemp, Display, TEXT("WUTEST damage %s %.1f -> %.1f at %.0f cm (frame %d)"),
					*Name, Pair.Value, Value, Distance, Frame);
				if (Frame < 770)
				{
					++DamageCounts.FindOrAdd(Name);
					if (bRangeTest && Distance < 400.0) Failed = true;
				}
				else if (bRangeTest)
				{
					UE_LOG(LogTemp, Error, TEXT("WUTEST unexpectedly damaged a blocked or out-of-range target"));
					Failed = true;
				}
			}
			Pair.Value = Value;
		}
		for (AActor* Actor : Weapons->ActorsBeHit)
		{
			if (IsValid(Actor) && Actor->IsA<ATestDamageActor>() && !Hits.Contains(Name))
			{
				UE_LOG(LogTemp, Display, TEXT("WUTEST HIT %s frame=%d"), *Name, Frame);
				Hits.Add(Name);
				if (!CaptureDir.IsEmpty())
				{
					ShotFrame = Frame + 4;
					ShotName = Name;
				}
			}
		}
		if (Frame == ShotFrame)
		{
			TArray<FString> Effects;
			for (TObjectIterator<UNiagaraComponent> It; It; ++It)
			{
				if (It->GetWorld() == Game && It->IsActive() && It->GetAsset())
				{
					Effects.AddUnique(It->GetAsset()->GetName());
				}
			}
			Effects.Sort();
			UE_LOG(LogTemp, Display, TEXT("WUTEST effects %s %s"), *ShotName, *FString::Join(Effects, TEXT(", ")));
			FScreenshotRequest::RequestScreenshot(CaptureDir / (ShotName + TEXT(".png")), true, false);
		}
		if (bRangeTest && !CaptureDir.IsEmpty() && (Name.StartsWith(TEXT("AM_WuDang_")) || Name == TEXT("AM_GreatSword_Switch")) && !FlightShots.Contains(Name))
		{
			for (TActorIterator<ASwordQiProjectile> It(Game); It; ++It)
			{
				if (!It->IsDissolving() && FVector::DistXY(It->GetActorLocation(), Hero->GetActorLocation()) > 290.0)
				{
					FScreenshotRequest::RequestScreenshot(CaptureDir / (Name + TEXT("_flight.png")), true, false);
					FlightShots.Add(Name);
					break;
				}
			}
		}
		if (bRangeTest && Frame > 1050 && !CaptureDir.IsEmpty())
		{
			for (TActorIterator<ASwordQiProjectile> It(Game); It; ++It)
			{
				if (It->IsDissolving() && ++WallDissolveFrames == 4)
				{
					FScreenshotRequest::RequestScreenshot(CaptureDir / TEXT("SwordQi_WallDissolve.png"), true, false);
				}
			}
		}
		if (Frame == 70 || (!bChain && (Frame == 290 || Frame == 490)) ||
			(bRangeTest && (Frame == 774 || Frame == 1010)))
		{
			// Keep one fixture across teleports even if actor iteration order changes.
			if (Frame == 70)
			{
				if (TActorIterator<ATestDamageActor> It(Game); It) TestTarget = *It;
			}
			if (!TestTarget.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("WUTEST missing target frame=%d"), Frame);
				FPlatformMisc::RequestExit(false);
				return false;
			}
			if (ATestDamageActor* Target = TestTarget.Get())
			{
				const FRotator Facing(0, 180, 0);
				const float StandOff = !bRangeTest ? 160.f : Frame == 774 ? 1470.f : 850.f;
				if (bRangeTest && Frame == 774)
				{
					// Test expiry above level geometry so an incidental wall cannot mask the limit.
					OriginalTargetLocation = Target->GetActorLocation();
					Target->SetActorLocation(OriginalTargetLocation + FVector(0, 0, 2200));
					Hero->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				}
				else if (bRangeTest && Frame == 1010)
				{
					Target->SetActorLocation(OriginalTargetLocation);
					Hero->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				}
				const FVector TestPosition = Target->GetActorLocation() + FVector(StandOff, 0, Frame == 774 ? 0 : 160);
				Hero->GetCharacterMovement()->StopMovementImmediately();
				if (!Hero->TeleportTo(TestPosition, Facing))
				{
					UE_LOG(LogTemp, Error, TEXT("WUTEST teleport failed frame=%d"), Frame);
					Failed = true;
				}
				UE_LOG(LogTemp, Display, TEXT("WUTEST setup frame=%d target=%s distance=%.0f"), Frame,
					*Target->GetName(), FVector::DistXY(Hero->GetActorLocation(), Target->GetActorLocation()));
				if (bRangeTest && Frame == 1010)
				{
					FActorSpawnParameters WallSpawn;
					WallSpawn.Name = TEXT("WudangSwordQiTestWall");
					WallSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AActor* Wall = Game->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, WallSpawn);
					if (Wall)
					{
						UBoxComponent* Shape = NewObject<UBoxComponent>(Wall, TEXT("SwordQiTestWall"));
						Wall->SetRootComponent(Shape);
						Shape->InitBoxExtent(FVector(20, 180, 250));
						Shape->SetCollisionObjectType(ECC_WorldStatic);
						Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
						Shape->SetCollisionResponseToAllChannels(ECR_Block);
						Shape->RegisterComponent();
						Wall->SetActorLocation(Target->GetActorLocation() + FVector(400, 0, 0));
						UStaticMeshComponent* Panel = NewObject<UStaticMeshComponent>(Wall, TEXT("VisiblePanel"));
						Panel->SetupAttachment(Shape);
						Panel->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
						Panel->SetRelativeScale3D(FVector(0.4, 3.6, 5.0));
						Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						Panel->RegisterComponent();
					}
				}
				PC->SetControlRotation(Facing);
			}
		}
		auto Tap = [&](int32 At, const FKey& Key)
		{
			if (Frame == At || Frame == At + 3)
			{
				PC->InputKey(FInputKeyEventArgs(Game->GetGameViewport()->Viewport, FInputDeviceId::CreateFromInternalId(0),
					Key, Frame == At ? IE_Pressed : IE_Released, Frame == At ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			}
		};
		Tap(110, bSwap ? EKeys::One : EKeys::Two);
		if (bSwap) Tap(180, EKeys::R); // 旧键位不得触发易武。
		Tap(225, EKeys::Tab);
		if (bChain)
		{
			// Chain inside the outgoing montage's cancel window, before it finishes.
			Tap(270, EKeys::Q);
			Tap(315, EKeys::Q);
			Tap(370, EKeys::E);
			for (TActorIterator<ASwordQiProjectile> Wave(Game); Wave; ++Wave)
			{
				if (!Wave->IsDissolving() && !Seen.Contains(*Wave))
				{
					Seen.Add(*Wave);
					++Launches.FindOrAdd(Name);
					UE_LOG(LogTemp, Display, TEXT("WUTEST launch %s frame=%d"), *Name, Frame);
				}
			}
			if (Frame < 540) return true;
			bool bPassed = Launches.Num() == 4;
			for (const TCHAR* Move : {TEXT("AM_WuDang_Switch"), TEXT("AM_WuDang_Q1"), TEXT("AM_WuDang_Q2"), TEXT("AM_WuDang_Special")})
			{
				bPassed &= Launches.FindRef(FString(Move)) == 1 && DamageCounts.FindRef(FString(Move)) == 1;
			}
			UE_LOG(LogTemp, Display, TEXT("WUTEST CHAIN %s launches=%d damage=%d"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Launches.Num(), DamageCounts.Num());
			FPlatformMisc::RequestExit(false);
			return false;
		}
		if (bSwap)
		{
			// Early input must leave the greatsword equipped. Retry in the authored cancel window.
			Tap(238, EKeys::Tab);
			Tap(300, EKeys::Tab);
			if (Frame == 200 && Weapons->CurrentWeapon != Weapons->FirstWeapon) Failed = true;
			if (Frame == 250 && (Weapons->CurrentWeapon != Weapons->SecondWeapon ||
				Name != TEXT("AM_GreatSword_Switch"))) Failed = true;
			if (Frame == 298 && !ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SwitchWeaponAttackWindow)) Failed = true;
			if (Frame == 318 && (Weapons->CurrentWeapon != Weapons->FirstWeapon ||
				Name != TEXT("AM_WuDang_Switch"))) Failed = true;
			if (Frame < 440) return true;
			const bool bDamageOK = DamageCounts.Num() == 2 &&
				DamageCounts.FindRef(TEXT("AM_GreatSword_Switch")) == 1 &&
				DamageCounts.FindRef(TEXT("AM_WuDang_Switch")) == 1;
			const bool bContactOK = bRangeTest ? Hits.IsEmpty() : Hits.Num() == 2;
			UE_LOG(LogTemp, Display, TEXT("WUTEST SWAP %s damage=%d melee=%d"),
				bDamageOK && bContactOK && !Failed ? TEXT("PASS") : TEXT("FAIL"), DamageCounts.Num(), Hits.Num());
			FPlatformMisc::RequestExit(false);
			return false;
		}
		Tap(238, EKeys::Tab); // 易武动作起手时禁止再次切换。
		Tap(330, EKeys::Q);
		Tap(343, EKeys::Q); // 窗口未开。
		Tap(375, EKeys::Q);
		Tap(510, EKeys::Q);
		Tap(540, EKeys::E);
		Tap(710, EKeys::E);
		Tap(780, EKeys::Q); // 第一段后不追击，检查自然超时。
		if (bRangeTest) Tap(1050, EKeys::E);
		const bool InCD = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackRealCDTag);
		const bool InProcess = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackProcessCDTag);
		auto Check = [&](int32 At, bool Condition)
		{
			if (Frame == At && !Condition)
			{
				UE_LOG(LogTemp, Error, TEXT("WUTEST unexpected state at frame %d"), Frame);
				Failed = true;
			}
		};
		Check(325, Weapons->CurrentWeapon == Weapons->FirstWeapon);
		Check(355, Name == TEXT("AM_WuDang_Q1") && InProcess && !InCD);
		Check(372, ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackWindow));
		Check(400, Name == TEXT("AM_WuDang_Q2") && InCD && !InProcess);
		Check(525, Name == TEXT("None") && InCD);
		Check(575, Name == TEXT("AM_WuDang_Special"));
		Check(728, Name == TEXT("None"));
		Check(810, Name == TEXT("AM_WuDang_Q1") && InProcess && !InCD);
		if (bRangeTest) Check(1080, Name == TEXT("AM_WuDang_Special"));
		Check(1280, !InProcess && InCD && Hero->ComboComp->KongFuAttackCount == 0);
		if (Frame >= 1300)
		{
			const bool HasAllDamage = DamageCounts.Num() == 4 &&
				DamageCounts.FindRef(TEXT("AM_WuDang_Q1")) == 1 &&
				DamageCounts.FindRef(TEXT("AM_WuDang_Q2")) == 1 &&
				DamageCounts.FindRef(TEXT("AM_WuDang_Special")) == 1 &&
				DamageCounts.FindRef(TEXT("AM_WuDang_Switch")) == 1;
			const bool Complete = HasAllDamage && (bRangeTest ? Hits.IsEmpty() : Hits.Num() == 4);
			UE_LOG(LogTemp, Display, TEXT("WUTEST %s hits=%d melee=%d range=%d"),
				Complete && !Failed ? TEXT("PASS") : TEXT("FAIL"), DamageCounts.Num(), Hits.Num(), bRangeTest);
			FPlatformMisc::RequestExit(false);
			return false;
		}
		return true;
	});
}

static FAutoConsoleCommandWithWorld Command(TEXT("ZeroG.TestWudang"), TEXT("Standalone Wudang input check"),
	FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
