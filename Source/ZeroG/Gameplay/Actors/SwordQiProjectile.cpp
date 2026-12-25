#include "SwordQiProjectile.h"

#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Effects/SwordQiWakeComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogSwordQi, Log, All);

namespace
{
constexpr float DissolveDuration = 0.24f;
constexpr float SweepDepth = 8.f;
}

ASwordQiProjectile::ASwordQiProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(45.f);
	PrimaryActorTick.bCanEverTick = true;

	Wave = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wave"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FlightRoot")));
	Wave->SetupAttachment(GetRootComponent());
	Wave->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wave->SetGenerateOverlapEvents(false);
	Wave->SetCastShadow(false);
	Wave->SetCanEverAffectNavigation(false);

	Trail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("WindTrail"));
	Trail->SetupAttachment(GetRootComponent());
	Trail->SetAutoActivate(false);
	Trail->SetCastShadow(false);
}

void ASwordQiProjectile::Initialize(const FSwordQiSettings& Settings, ECollisionChannel Channel,
	FGameplayEffectSpecHandle Damage, TSharedPtr<FSwordQiHitTargets> InHitTargets)
{
	Visual = Settings.Visual;
	BladeAngle = Visual.InitialAngle;
	WaveExtent.X = FMath::Clamp(Settings.HalfWidth, 10.f, 160.f);
	WaveExtent.Y = FMath::Clamp(Settings.HalfHeight, 10.f, 120.f);
	FlightSpeed = FMath::Clamp(Settings.Speed, 100.f, 6000.f);
	TraceChannel = Channel;
	DamageSpec = MoveTemp(Damage);
	HitTargets = MoveTemp(InHitTargets);
	QueryParams = FCollisionQueryParams(SCENE_QUERY_STAT(SwordQi), false, GetOwner());
	QueryParams.AddIgnoredActor(this);
	if (const AZeroGCharacter* Character = Cast<AZeroGCharacter>(GetOwner()); Character && Character->WeaponComp)
	{
		QueryParams.AddIgnoredActor(Character->WeaponComp->FirstWeapon);
		QueryParams.AddIgnoredActor(Character->WeaponComp->SecondWeapon);
		if (IsValid(Character->WeaponComp->CurrentWeapon))
		{
			UStaticMeshComponent* Mesh = Character->WeaponComp->CurrentWeapon->GetWeaponMesh();
			if (Mesh && Mesh->DoesSocketExist(TEXT("End")))
			{
				Blade = Mesh;
				InitialTip = Mesh->GetSocketLocation(TEXT("End")) - Character->GetActorLocation();
			}
		}
	}
}

void ASwordQiProjectile::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(HasAuthority() || bDissolving || Wake);
	OnRep_Visual();
}

void ASwordQiProjectile::SampleBlade(float DeltaSeconds)
{
	UStaticMeshComponent* Mesh = Blade.Get();
	if (!Mesh || !IsValid(GetOwner()))
	{
		return;
	}

	// Keep the hand's contribution to the cut, removing only character translation.
	const FVector Tip = Mesh->GetSocketLocation(TEXT("End")) - GetOwner()->GetActorLocation();
	const FVector Travel = Tip - InitialTip;
	const double Lateral = FVector::DotProduct(Travel, GetActorRightVector());
	const double Sweep = FMath::Sqrt(Lateral * Lateral + Travel.Z * Travel.Z);
	if (Sweep > FMath::Max(8.f, PeakSweep))
	{
		PeakSweep = Sweep;
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Travel.Z, Lateral));
		// Choose the nearest orientation of the blade plane, then constrain noisy starts.
		const float Deviation = FMath::UnwindDegrees(2.f * (Angle - Visual.InitialAngle)) * 0.5f;
		// Narrow thrusts only inherit a small amount of wrist rotation.
		const float Influence = Visual.bFollowSwing ? 0.48f : 0.12f;
		BladeAngle = Visual.InitialAngle + Deviation * Influence;
		UpdateWavePose();
	}
	SampleTime += DeltaSeconds;
	if (SampleTime >= 0.115f)
	{
		UE_LOG(LogSwordQi, Verbose, TEXT("Blade swing %.1f deg, travel %.1f cm"), BladeAngle, PeakSweep);
		Blade.Reset();
		ForceNetUpdate();
	}
}

void ASwordQiProjectile::UpdateWavePose()
{
	const FRotator Orientation(0.f, 0.f, -BladeAngle);
	Wave->SetRelativeRotation(Orientation);
	Trail->SetRelativeRotation(Orientation);
}

void ASwordQiProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Wake)
	{
		Wake->Advance(DeltaSeconds, Wave->GetComponentQuat(), bDissolving);
	}
	if (bDissolving)
	{
		DissolveElapsed += DeltaSeconds;
		const float Progress = FMath::Min(DissolveElapsed / DissolveDuration, 1.f);
		if (WaveMaterial)
		{
			WaveMaterial->SetScalarParameterValue(TEXT("Dissolve"), Progress);
			WaveMaterial->SetScalarParameterValue(TEXT("Flash"), bBrightDissolve ? 1.f - Progress : 0.f);
		}
		if (Progress >= 1.f)
		{
			Wave->SetVisibility(false);
			SetActorTickEnabled(false);
		}
		return;
	}

	if (!HasAuthority())
	{
		return;
	}

	AZeroGCharacter* Character = Cast<AZeroGCharacter>(GetOwner());
	if (!IsValid(Character))
	{
		Destroy();
		return;
	}

	SampleBlade(DeltaSeconds);
	const float Step = FMath::Min(FlightSpeed * DeltaSeconds, Range - DistanceTravelled);
	const FVector Start = GetActorLocation();
	const FVector Direction = GetActorForwardVector();
	const FVector End = Start + Direction * Step;

	FHitResult Hit;
	const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(SweepDepth, WaveExtent.X, WaveExtent.Y));
	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, GetActorQuat(), TraceChannel, Shape, QueryParams))
	{
		SetActorLocation(Hit.Location);
		const bool bHitEnemy = Character->ApplySwordQiHit(Hit, DamageSpec, HitTargets);
		if (bHitEnemy)
		{
			UE_LOG(LogSwordQi, Verbose, TEXT("Applied sword qi at %.1f cm on %s"),
				DistanceTravelled + Step * Hit.Time, *GetNameSafe(Hit.GetActor()));
		}
		else
		{
			UE_LOG(LogSwordQi, Verbose, TEXT("Stopped at %.1f cm by %s"),
				DistanceTravelled + Step * Hit.Time, *GetNameSafe(Hit.GetActor()));
		}
		BeginDissolve(bHitEnemy);
		return;
	}

	SetActorLocation(End);
	DistanceTravelled += Step;
	if (DistanceTravelled >= Range - UE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogSwordQi, Verbose, TEXT("Expired at %.0f cm"), DistanceTravelled);
		BeginDissolve(false);
	}
}

void ASwordQiProjectile::ShowBladeContact(const FHitResult& Hit)
{
	if (!HasAuthority() || !Visual.Mesh)
	{
		return;
	}

	// A blade hit uses the same material and palette, with a tighter flash at the point of contact.
	const FTransform Transform(GetActorRotation(), Hit.ImpactPoint + Hit.ImpactNormal * 4.f);
	ASwordQiProjectile* Contact = GetWorld()->SpawnActorDeferred<ASwordQiProjectile>(
		StaticClass(), Transform, GetOwner(), GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Contact)
	{
		Contact->Visual = Visual;
		Contact->Visual.Trail = nullptr;
		Contact->Visual.WakeMaterial = nullptr;
		Contact->BladeAngle = BladeAngle;
		Contact->WaveExtent = FVector2D(FMath::Min(WaveExtent.X * 0.62, 52.0), FMath::Min(WaveExtent.Y, 27.0));
		Contact->FinishSpawning(Transform);
		Contact->BeginDissolve(true);
	}
}

void ASwordQiProjectile::BeginDissolve(bool bHitEnemy)
{
	// Keep the hit location stable while clients play the same brief dissolve.
	bBrightDissolve = bHitEnemy;
	bDissolving = true;
	OnRep_Dissolving();
	SetLifeSpan(0.36f);
	ForceNetUpdate();
}

void ASwordQiProjectile::OnRep_Dissolving()
{
	if (bDissolving)
	{
		DissolveElapsed = 0.f;
		Trail->Deactivate();
		SetActorTickEnabled(GetNetMode() != NM_DedicatedServer);
	}
}

void ASwordQiProjectile::OnRep_Visual()
{
	if (GetNetMode() == NM_DedicatedServer || !Visual.Mesh)
	{
		return;
	}

	UpdateWavePose();
	if (Visual.WakeMaterial && !Wake && !bDissolving && USwordQiWakeComponent::IsWakeEnabled())
	{
		Wake = NewObject<USwordQiWakeComponent>(this);
		Wake->RegisterComponent();
		Wake->Start(Visual.WakeMaterial, Visual.Tint, WaveExtent.X, Wave->GetComponentQuat());
		SetActorTickEnabled(true);
	}
	if (Visual.Trail && !bDissolving && Trail->GetAsset() != Visual.Trail)
	{
		Trail->SetAsset(Visual.Trail);
		Trail->SetRelativeLocation(FVector(-30.f, 0.f, 0.f));
		Trail->SetRelativeScale3D(FVector(0.42f));
		Trail->Activate(true);
	}
	Wave->SetStaticMesh(Visual.Mesh);
	// Keep the actor transform unscaled so replication and the sweep use the same basis.
	Wave->SetRelativeScale3D(FVector(20.f, WaveExtent.X * 1.55f, FMath::Max(32.0, WaveExtent.Y * 1.7)));
	if (Visual.Material && !WaveMaterial)
	{
		WaveMaterial = Wave->CreateDynamicMaterialInstance(0, Visual.Material);
		if (WaveMaterial)
		{
			WaveMaterial->SetVectorParameterValue(TEXT("Tint"), Visual.Tint);
		}
	}
}

void ASwordQiProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASwordQiProjectile, Visual);
	DOREPLIFETIME(ASwordQiProjectile, BladeAngle);
	DOREPLIFETIME(ASwordQiProjectile, WaveExtent);
	DOREPLIFETIME(ASwordQiProjectile, bBrightDissolve);
	DOREPLIFETIME(ASwordQiProjectile, bDissolving);
}
