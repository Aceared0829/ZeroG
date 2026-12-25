// Fill out your copyright notice in the Description page of Project Settings.


#include "WeaponComponent.h"

#include "AbilitySystemLog.h"
#include "AbilitySystemInterface.h"
#include "GameplayCueFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "CollisionShape.h"
#include "TimerManager.h"

#include "Animation/AnimSequence.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"

#include "GameFramework/Character.h"

#include "Net/UnrealNetwork.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "ZeroG/Player/ZeroGCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogWeaponComp, Log, All);


// Sets default values for this component's properties
UWeaponComponent::UWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}


// Called when the game starts
void UWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	
	InitializeAttachWeaponMeshComp();
	if (auto* Traversal = GetOwner()->FindComponentByClass<UTraversalComponent>())
	{
		Traversal->OnTraversalStateChanged.AddUObject(this, &UWeaponComponent::SetTraversalGrip);
	}
	SetComponentTickEnabled(false);
	TraceQueryParams.AddIgnoredActor(GetOwner());
	//异步加载武器（避免同步 SpawnActor 阻塞主线程）
	PreLoadWeaponsAsync();
}

void UWeaponComponent::EnsureAbilitiesPreGranted()
{
	if (bWeaponAbilitiesPreGranted) return;

	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		return; // 下次 Equip/Unequip 时重试
	}
	UAbilitySystemComponent* ASC = Cast<IAbilitySystemInterface>(OwnerActor)->GetAbilitySystemComponent();
	if (!ASC)
	{
		return; // 下次 Equip/Unequip 时重试
	}

	bWeaponAbilitiesPreGranted = true;

	if (HarmedWeaponAbilityClass)
	{
		CachedHarmedWeaponHandle = ASC->K2_GiveAbility(HarmedWeaponAbilityClass);
	}
	if (UnHarmedWeaponAbilityClass)
	{
		CachedUnHarmedWeaponHandle = ASC->K2_GiveAbility(UnHarmedWeaponAbilityClass);
	}
}

void UWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* Traversal = GetOwner()->FindComponentByClass<UTraversalComponent>())
		Traversal->OnTraversalStateChanged.RemoveAll(this);
	SetTraversalGrip(false);
	UpdateGripBlend(1.f);
	SetWeaponTraceActive(false);
	WeaponPreloadHandle.Reset();
	Super::EndPlay(EndPlayReason);
}

void UWeaponComponent::PreLoadWeaponsAsync()
{
	TArray<FSoftObjectPath> Paths;
	if (FirstWeaponClass)
	{
		Paths.Add(FSoftObjectPath(FirstWeaponClass->GetPathName()));
	}
	if (SecondWeaponClass)
	{
		Paths.Add(FSoftObjectPath(SecondWeaponClass->GetPathName()));
	}
	// 动画蓝图可能在工作线程查询姿势。生成武器前加载，查询时只读。
	for (const auto& Entry : WeaponIdleAnimMap)
	{
		if (!Entry.Value.IsNull())
		{
			Paths.AddUnique(Entry.Value.ToSoftObjectPath());
		}
	}

	if (Paths.IsEmpty())
	{
		return;
	}

	WeaponPreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		MoveTemp(Paths), FStreamableDelegate::CreateWeakLambda(this, [this]()
		{
			// 不在异步加载回调里创建角色或物理组件。
			if (HasBegunPlay() && GetWorld())
			{
				GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UWeaponComponent::LoadWeaponsByDefault);
			}
		}));
}

void UWeaponComponent::InitializeAttachWeaponMeshComp()
{
	if (AZeroGCharacter* ZeroGCharacter = Cast<AZeroGCharacter>(GetOwner()))
	{
		//如果角色有专门的重定向网格体，就优先绑定它
		AttachWeaponMeshComp = ZeroGCharacter->GetRetargetedMesh();
		return;
	}
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter) return;
	//默认绑定的网格体
	USkeletalMeshComponent* CharacterMesh = OwnerCharacter->GetMesh();
	if (!CharacterMesh) return;
	TArray<USceneComponent*> Components;
	CharacterMesh->GetChildrenComponents(true, Components);
	for (const auto& Component : Components)
	{
		if (Component->GetClass() == USkeletalMeshComponent::StaticClass())
		{
			AttachWeaponMeshComp = Cast<USkeletalMeshComponent>(Component);
			break;
		}
	}
	//如果没有找到指定的子组件，就默认使用角色的主网格体作为挂载点（虽然不太合理，但至少不会崩溃）
	if (!AttachWeaponMeshComp) AttachWeaponMeshComp = CharacterMesh;
}

void UWeaponComponent::LoadWeaponsByDefault()
{
	if (!HasBegunPlay() || !IsValid(AttachWeaponMeshComp))
	{
		UE_LOG(LogTemp, Error, TEXT("AttachWeaponMeshComp is null! Cannot attach weapons."));
		return;
	}

	// 清理已有武器实例
	if (FirstWeapon)
	{
		FirstWeapon->Destroy();
		FirstWeapon = nullptr;
	}
	if (SecondWeapon)
	{
		SecondWeapon->Destroy();
		SecondWeapon = nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 生成并挂载第一把武器
	if (FirstWeaponClass)
	{
		FirstWeapon = GetWorld()->SpawnActor<AWeapon>(FirstWeaponClass, FVector::ZeroVector, FRotator::ZeroRotator,
		                                              SpawnParams);
		if (!FirstWeapon)
		{
			UE_LOG(LogTemp, Warning, TEXT("Failed to spawn FirstWeapon."));
		}
		else
		{
			FirstWeapon->SetOwner(GetOwner());

			if (AttachWeaponMeshComp->DoesSocketExist(FirstWeapon->UnEquipAttachSocketName))
			{
				FirstWeapon->AttachToComponent(
					AttachWeaponMeshComp,
					FAttachmentTransformRules::SnapToTargetIncludingScale,
					FirstWeapon->UnEquipAttachSocketName);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Socket '%s' does not exist on AttachWeaponMeshComp for FirstWeapon!"),
				       *FirstWeapon->UnEquipAttachSocketName.ToString());
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("FirstWeaponClass is null!"));
	}

	// 生成并挂载第二把武器
	if (SecondWeaponClass)
	{
		SecondWeapon = GetWorld()->SpawnActor<AWeapon>(SecondWeaponClass, FVector::ZeroVector, FRotator::ZeroRotator,
		                                               SpawnParams);
		if (!SecondWeapon)
		{
			UE_LOG(LogTemp, Warning, TEXT("Failed to spawn SecondWeapon."));
		}
		else
		{
			SecondWeapon->SetOwner(GetOwner());

			if (AttachWeaponMeshComp->DoesSocketExist(SecondWeapon->UnEquipAttachSocketName))
			{
				SecondWeapon->AttachToComponent(
					AttachWeaponMeshComp,
					FAttachmentTransformRules::SnapToTargetIncludingScale,
					SecondWeapon->UnEquipAttachSocketName);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Socket '%s' does not exist on AttachWeaponMeshComp for SecondWeapon!"),
				       *SecondWeapon->UnEquipAttachSocketName.ToString());
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("SecondWeaponClass is null!"));
	}
}


void UWeaponComponent::SetTraversalGrip(bool bStow)
{
	AWeapon* Weapon = CurrentWeapon.Get();
	if (!bStow && StowedWeapon.Get() != Weapon)
	{
		StowedWeapon.Reset();
		return;
	}
	if (!IsValid(Weapon) || !IsValid(AttachWeaponMeshComp) || bIsDoingWeaponTrace) return;
	const FName Socket = bStow ? Weapon->UnEquipAttachSocketName : Weapon->EquipAttachSocketName;
	if (!AttachWeaponMeshComp->DoesSocketExist(Socket)) return;
	if (!Weapon->AttachToComponent(AttachWeaponMeshComp, FAttachmentTransformRules::KeepWorldTransform, Socket)) return;
	StowedWeapon = bStow ? Weapon : nullptr;
	BlendingWeapon = Weapon;
	GripStart = Weapon->GetRootComponent()->GetRelativeTransform();
	GripAlpha = 0.f;
	SetComponentTickEnabled(true);
}

void UWeaponComponent::UpdateGripBlend(float DeltaTime)
{
	if (GripAlpha >= 1.f) return;
	if (BlendingWeapon.IsValid() && BlendingWeapon.Get() == CurrentWeapon.Get())
	{
		GripAlpha = FMath::Min(1.f, GripAlpha + DeltaTime / .12f);
		FTransform Relative;
		Relative.Blend(GripStart, FTransform::Identity, FMath::SmoothStep(0.f, 1.f, GripAlpha));
		BlendingWeapon->GetRootComponent()->SetRelativeTransform(Relative);
	}
	else
	{
		GripAlpha = 1.f;
	}
	if (GripAlpha >= 1.f)
	{
		BlendingWeapon.Reset();
		if (!bIsDoingWeaponTrace) SetComponentTickEnabled(false);
	}
}

void UWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                     FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateGripBlend(DeltaTime);

	if (bIsDoingWeaponTrace && ++WeaponTraceFrameCounter >= WeaponTraceFrameInterval)
	{
		WeaponTraceFrameCounter = 0;
		DoWeaponTrace();
	}
}

//装备武器到手上，传入参数决定是第一把还是第二把
void UWeaponComponent::EquipWeaponToHand(bool bIsFirstWeapon)
{
	AWeapon* Target = bIsFirstWeapon ? FirstWeapon.Get() : SecondWeapon.Get();
	if (CurrentWeapon || !IsValid(Target))
	{
		return;
	}
	EnsureAbilitiesPreGranted();
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		return;
	}
	UAbilitySystemComponent* AbilitySystemComp = Cast<IAbilitySystemInterface>(OwnerActor)->GetAbilitySystemComponent();
	if (!AbilitySystemComp)
	{
		return;
	}
	WillToEquipWeapon = Target;
	if (!AbilitySystemComp->TryActivateAbilityByClass(HarmedWeaponAbilityClass))
	{
		WillToEquipWeapon = nullptr;
	}
}

void UWeaponComponent::UnequipCurrentWeapon()
{
	//如果当前没有武器了,就不会触发
	if (!CurrentWeapon)
	{
		return;
	}
	EnsureAbilitiesPreGranted();

	LastEquippedWeapon = CurrentWeapon;
	WillToEquipWeapon = nullptr;
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		return;
	}
	UAbilitySystemComponent* AbilitySystemComp = Cast<IAbilitySystemInterface>(OwnerActor)->GetAbilitySystemComponent();
	if (!AbilitySystemComp)
	{
		return;
	}
	AbilitySystemComp->TryActivateAbilityByClass(UnHarmedWeaponAbilityClass);
}

void UWeaponComponent::HandleTraceHit(const FHitResult& HitResult)
{
	//这里我们直接广播这个事件就好了，具体的伤害评估和效果播放等逻辑都交给蓝图来实现，这样更灵活
	OnTraceHit.Broadcast(HitResult);
	
}

bool UWeaponComponent::CommitWeaponChange(AWeapon* Target)
{
	AWeapon* Previous = CurrentWeapon.Get();
	if (Previous == Target || !IsValid(AttachWeaponMeshComp) ||
		(Target && !IsValid(Target)) || (Previous && !IsValid(Previous)))
	{
		return false;
	}

	UpdateGripBlend(1.f);
	const auto& Rules = FAttachmentTransformRules::SnapToTargetIncludingScale;
	if (Previous && !Previous->AttachToComponent(AttachWeaponMeshComp, Rules, Previous->UnEquipAttachSocketName))
	{
		return false;
	}
	if (Target && !Target->AttachToComponent(AttachWeaponMeshComp, Rules, Target->EquipAttachSocketName))
	{
		if (Previous)
		{
			Previous->AttachToComponent(AttachWeaponMeshComp, Rules, Previous->EquipAttachSocketName);
		}
		return false;
	}

	SetWeaponTraceActive(false);
	LastEquippedWeapon = Target ? Target : Previous;
	StowedWeapon.Reset();
	CurrentWeapon = Target;
	WillToEquipWeapon = nullptr;
	OnUpdateWeapon.Broadcast();
	return true;
}

void UWeaponComponent::SetWeaponTraceActive(bool bActive)
{
	if (bActive)
	{
		BeginWeaponTrace(nullptr, nullptr, 1.f);
		return;
	}

	if (IsValid(ActiveSwingEffect))
	{
		ActiveSwingEffect->ReleaseToPool();
	}
	ActiveSwingEffect = nullptr;
	ActiveImpactEffect = nullptr;
	bSwordQiTrace = false;

	if (bIsDoingWeaponTrace && IsValid(CurrentWeapon) && IsValid(CurrentWeapon->WeaponSwingEffect))
	{
		CurrentWeapon->WeaponSwingEffect->Deactivate();
	}
	UpdateWeaponTraceState(false);
}

void UWeaponComponent::BeginWeaponTrace(UNiagaraSystem* SwingEffect, UNiagaraSystem* ImpactEffect, float ImpactScale)
{
	SetWeaponTraceActive(false);
	if (!IsValid(CurrentWeapon))
	{
		return;
	}

	// An attack interrupting the return blend must trace from the hand immediately.
	SetTraversalGrip(false);
	UpdateGripBlend(1.f);
	ActiveImpactEffect = ImpactEffect;
	ActiveImpactScale = ImpactScale;
	UpdateWeaponTraceState(true);

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UNiagaraComponent* WeaponTrail = CurrentWeapon->WeaponSwingEffect;
	if (SwingEffect && IsValid(WeaponTrail))
	{
		ActiveSwingEffect = UNiagaraFunctionLibrary::SpawnSystemAttached(SwingEffect, WeaponTrail, NAME_None,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			false, true, ENCPoolMethod::ManualRelease);
	}
	else if (CurrentWeapon->bIsWeaponSwingEffectActive && IsValid(WeaponTrail))
	{
		WeaponTrail->Activate(true);
	}
}

void UWeaponComponent::ReleaseSwordQi(const FSwordQiSettings& Settings)
{
	bSwordQiTrace = bIsDoingWeaponTrace && Settings.bEnabled;
	if (bSwordQiTrace && GetOwnerRole() == ROLE_Authority && IsValid(CurrentWeapon))
	{
		if (AZeroGCharacter* Character = Cast<AZeroGCharacter>(GetOwner()))
		{
			Character->ReleaseSwordQi(Settings, TraceChannel);
		}
	}
}

void UWeaponComponent::UpdateWeaponTraceState(bool bActive)
{
	if (AZeroGCharacter* Player = Cast<AZeroGCharacter>(GetOwner()))
	{
		if (bActive) Player->BeginHitWindow(this);
		else Player->EndHitWindow(this);
	}
	bIsDoingWeaponTrace = bActive;
	ActorsBeHit.Reset();
	WeaponTraceFrameCounter = 0;
	const bool bTraceHere = bActive && GetOwner() && GetOwner()->GetLocalRole() >= ROLE_AutonomousProxy;
	if (bTraceHere)
	{
		UpdateAllSocketLocations();
	}
	SetComponentTickEnabled(bTraceHere || GripAlpha < 1.f);
}

void UWeaponComponent::PlayTraceHitEffect(const FHitResult& HitResult)
{
	if (bSwordQiTrace)
	{
		// Confirmed blade and projectile hits play the shared sword qi visual.
		return;
	}

	AActor* Target = HitResult.GetActor();
	if (!IsValid(Target))
	{
		return;
	}

	if (ActiveImpactEffect)
	{
		const IAbilitySystemInterface* TargetAbilitySystem = Cast<IAbilitySystemInterface>(Target);
		if (GetOwnerRole() == ROLE_Authority && TargetAbilitySystem &&
			TargetAbilitySystem->GetAbilitySystemComponent() && Target->ActorHasTag(TEXT("Enemy")))
		{
			MulticastPlayTraceImpact(ActiveImpactEffect, HitResult.ImpactPoint,
				GetOwner()->GetActorForwardVector(), ActiveImpactScale);
		}
		return;
	}

	static const FGameplayTag HitCue = FGameplayTag::RequestGameplayTag(TEXT("GameplayCue.Hit"));
	FGameplayCueParameters Params;
	Params.Location = HitResult.ImpactPoint;
	Params.Normal = HitResult.ImpactNormal;
	UGameplayCueFunctionLibrary::ExecuteGameplayCueOnActor(Target, HitCue, Params);
}

void UWeaponComponent::MulticastPlayTraceImpact_Implementation(UNiagaraSystem* Effect,
	FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction, float Scale)
{
	UWorld* World = GetWorld();
	if (!Effect || !World || World->bIsTearingDown || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UNiagaraComponent* Impact = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, Location,
		Direction.Rotation(), FVector(Scale), false, true, ENCPoolMethod::ManualRelease);
	if (Impact)
	{
		// Imported systems must not obscure the next strike or accumulate in a combo.
		FTimerHandle ImpactTimer;
		World->GetTimerManager().SetTimer(ImpactTimer, FTimerDelegate::CreateWeakLambda(Impact, [Impact]()
		{
			Impact->DeactivateImmediate();
			Impact->ReleaseToPool();
		}), 0.75f, false);
	}
}

void UWeaponComponent::UpdateAllSocketLocations()
{
	UStaticMeshComponent* Mesh = IsValid(CurrentWeapon) ? CurrentWeapon->GetWeaponMesh() : nullptr;
	PreviousSocketLocations.Reset(WeaponSocketNames.Num());
	if (Mesh)
	{
		for (const FName Name : WeaponSocketNames)
		{
			PreviousSocketLocations.Add(Mesh->GetSocketLocation(Name));
		}
	}
}

void UWeaponComponent::DoWeaponTrace()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UWeaponComponent::DoWeaponTrace);
	AWeapon* Weapon = CurrentWeapon.Get();
	UWorld* World = GetWorld();
	if (bTracing || !IsValid(Weapon) || !World || WeaponSocketNames.IsEmpty())
	{
		return;
	}
	UStaticMeshComponent* Mesh = Weapon->GetWeaponMesh();
	const UStaticMesh* Blade = IsValid(Mesh) ? Mesh->GetStaticMesh() : nullptr;
	if (!Blade)
	{
		return;
	}
	TGuardValue<bool> TraceGuard(bTracing, true);
	if (PreviousSocketLocations.Num() != WeaponSocketNames.Num())
	{
		UpdateAllSocketLocations();
	}

	FCollisionShape Shape;
	switch (WeaponTraceType)
	{
	case ETraceShapeType::BoxTrace: Shape = FCollisionShape::MakeBox(Weapon->HalfSize); break;
	case ETraceShapeType::SphereTrace: Shape = FCollisionShape::MakeSphere(Weapon->Radius); break;
	case ETraceShapeType::CapsuleTrace: Shape = FCollisionShape::MakeCapsule(Weapon->Radius, Weapon->HalfHeight); break;
	case ETraceShapeType::LineTrace: break;
	default: return;
	}

	const FTransform BladeTransform = Mesh->GetComponentTransform();
	const FQuat Rotation = BladeTransform.GetRotation();
	auto Sweep = [&](const FVector& Start, const FVector& End)
	{
		TraceHits.Reset();
		if (WeaponTraceType == ETraceShapeType::LineTrace)
		{
			World->LineTraceMultiByChannel(TraceHits, Start, End, TraceChannel, TraceQueryParams, TraceResponseParams);
		}
		else
		{
			World->SweepMultiByChannel(TraceHits, Start, End, Rotation, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);
		}
		TraceHelpers::ProcessMultiHits(TraceHits, ActorsBeHit, [this](const FHitResult& Hit) { HandleTraceHit(Hit); });
	};

	FVector PreviousOnBlade = FVector::ZeroVector;
	for (int32 Index = 0; Index < WeaponSocketNames.Num(); ++Index)
	{
		const UStaticMeshSocket* Socket = Blade->FindSocket(WeaponSocketNames[Index]);
		if (!Socket)
		{
			if (Index == 0) return;
			continue;
		}
		const FVector Current = BladeTransform.TransformPosition(Socket->RelativeLocation);
		const FVector LastFrame = PreviousSocketLocations[Index];
		PreviousSocketLocations[Index] = Current;
		if (Index == 0)
		{
			PreviousOnBlade = Current;
		}
		// 同时覆盖当前刀刃及每个插槽的帧间轨迹，仅合并完全相同的查询。
		Sweep(PreviousOnBlade, Current);
		if (CurrentWeapon != Weapon || !IsValid(Weapon) || !IsValid(Blade)) return;
		if (LastFrame != PreviousOnBlade)
		{
			Sweep(LastFrame, Current);
			if (CurrentWeapon != Weapon || !IsValid(Weapon) || !IsValid(Blade)) return;
		}
		PreviousOnBlade = Current;
	}
}

UAnimSequence* UWeaponComponent::GetWeaponIdleAnimByCurrentWeapon() const
{
	if (!CurrentWeapon) return nullptr;
	const EWeaponType WeaponType = CurrentWeapon->KongFuData.WeaponType;
	if (const TSoftObjectPtr<UAnimSequence>* Found = WeaponIdleAnimMap.Find(WeaponType))
	{
		return Found->Get();
	}
	return nullptr;
}


bool UWeaponComponent::UsingWeapon() const
{
	return IsValid(CurrentWeapon);
}

