// Copyright ZhaoZining. All Rights Reserved.

/** 实现玩家角色的 GAS 生命周期、武器攻击贡献与命中反馈。 */
#include "ZeroGCharacter.h"

#include "TimerManager.h"
#include "ZeroGPlayerState.h"
#include "ZeroGController.h"
#include "ZeroGHitCameraShake.h"
#include "GameFramework/PlayerController.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundCue.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "ProfilingDebugging/StallDetector.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "InputAction.h"
#include "ZeroG/Gameplay/Abilities/GameplayAbility_SwitchWeaponAttack.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameplayPrediction.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/Actors/SwordQiProjectile.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/HitDetectionComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/DataAsset_AttributeSet_PlayerState.h"


// Sets default values
AZeroGCharacter::AZeroGCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UInputAction> JumpAsset(TEXT("/MotionMatchingInCpp/Input/IA_Jump.IA_Jump"));
	TraversalJumpAction = JumpAsset.Object;
	HitCameraShakeClass = UZeroGHitCameraShake::StaticClass();
	
	RetargetedSkeletalMeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RetargetedSkeletalMeshComp"));
	checkf(RetargetedSkeletalMeshComp, TEXT("RetargetedSkeletalMeshComp"));
	RetargetedSkeletalMeshComp->SetupAttachment(GetMesh());
	
	ComboComp = CreateDefaultSubobject<UComboComponent>(TEXT("ComboComponent"));
	checkf(ComboComp, TEXT("ComboComponent"));
	ComboComp->SetIsReplicated(true);
	ComboComp->SetAutoActivate(true);
	
	WeaponComp = CreateDefaultSubobject<UWeaponComponent>(TEXT("WeaponComponent"));
	checkf(WeaponComp, TEXT("WeaponComponent"));
	WeaponComp->SetIsReplicated(true);
	WeaponComp->SetAutoActivate(true);
	
	AttackMotionWarpingBoxComp = CreateDefaultSubobject<UAttackBoxComponent>(TEXT("MotionWarpingBoxComp"));
	checkf(AttackMotionWarpingBoxComp, TEXT("MotionWarpingBoxComp"));
	AttackMotionWarpingBoxComp->SetupAttachment(RootComponent);
}

// Called when the game starts or when spawned
void AZeroGCharacter::PostInitializeComponents() 
{
	Super::PostInitializeComponents();
	if (auto* Traversal = FindComponentByClass<UTraversalComponent>()) Traversal->SetIsReplicated(true);
	
	if (WeaponComp)
	{ 
		WeaponComp->OnUpdateWeapon.AddDynamic(this, &AZeroGCharacter::HandleWeaponChanged);
		// ★ 合并回调：一次广播完成卡刀 + 音效 + 伤害
		WeaponComp->OnTraceHit.AddDynamic(this, &AZeroGCharacter::HandleTraceHitCombined);
	}
	if (HitDetectionComp)
	{
		HitDetectionComp->OnTraceHit.AddDynamic(this, &AZeroGCharacter::HandleTraceHitCombined);
	}

}

// Called when the game starts or when spawned
void AZeroGCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		TArray<FSoftObjectPath> Sounds;
		for (const auto& Pair : HitSoundMap)
		{
			if (!Pair.Value.IsNull())
			{
				Sounds.AddUnique(Pair.Value.ToSoftObjectPath());
			}
		}
		if (!Sounds.IsEmpty())
		{
			HitSoundPreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Sounds));
		}
	}
}

void AZeroGCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HitSoundPreloadHandle.Reset();
	RemoveWeaponAttackContribution();
	Super::EndPlay(EndPlayReason);
}

// Called every frame
void AZeroGCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Called to bind functionality to input
void AZeroGCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent); Input && SwitchWeaponAttackAction)
	{
		Input->BindAction(SwitchWeaponAttackAction, ETriggerEvent::Started, this, &AZeroGCharacter::RequestSwitchWeaponAttack);
	}
}

bool AZeroGCharacter::CanStartTraversal() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	static const FGameplayTag Attack = FGameplayTag::RequestGameplayTag(TEXT("Combo.Attack"));
	static const FGameplayTag Dodge = FGameplayTag::RequestGameplayTag(TEXT("Combo.Dodge"));
	return ASC && !ASC->HasMatchingGameplayTag(Attack) && !ASC->HasMatchingGameplayTag(Dodge);
}

void AZeroGCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	bJumpHeld = false;
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input || !TraversalJumpAction || !FindComponentByClass<UTraversalComponent>()) return;

	// PawnClientRestart binds blueprint delegates after SetupPlayerInputComponent.
	// Replace only this pawn's jump bindings, including those in older offline packs.
	TArray<uint32> Handles;
	for (const auto& Binding : Input->GetActionEventBindings())
	{
		if (Binding->GetAction() == TraversalJumpAction && Binding->IsBoundToObject(this))
			Handles.Add(Binding->GetHandle());
	}
	for (uint32 Handle : Handles) Input->RemoveBindingByHandle(Handle);
	Input->BindAction(TraversalJumpAction, ETriggerEvent::Started, this, &AZeroGCharacter::HandleJumpStarted);
	Input->BindAction(TraversalJumpAction, ETriggerEvent::Triggered, this, &AZeroGCharacter::HandleJumpHeld);
	Input->BindAction(TraversalJumpAction, ETriggerEvent::Completed, this, &AZeroGCharacter::HandleJumpReleased);
	Input->BindAction(TraversalJumpAction, ETriggerEvent::Canceled, this, &AZeroGCharacter::HandleJumpReleased);
}

void AZeroGCharacter::HandleJumpStarted()
{
	bJumpHeld = true;
	JumpStartedFrame = GFrameCounter;
	auto* Traversal = FindComponentByClass<UTraversalComponent>();
	if (Traversal)
	{
		const auto Status = Traversal->TryStartTraversal(Traversal->BuildTraversalCheckInputs());
		if (Status == ETraversalAttempt::Started || Status == ETraversalAttempt::Busy) return;
	}
	Jump();
}

void AZeroGCharacter::HandleJumpHeld()
{
	if (!bJumpHeld || GFrameCounter == JumpStartedFrame) return;
	if (auto* Traversal = FindComponentByClass<UTraversalComponent>(); Traversal && !Traversal->bIsDoingTraversalAction)
	{
		Traversal->TryStartTraversal(Traversal->BuildTraversalCheckInputs());
	}
}

void AZeroGCharacter::HandleJumpReleased()
{
	bJumpHeld = false;
	StopJumping();
}

void AZeroGCharacter::RequestSwitchWeaponAttack()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->TryActivateAbilityByClass(UGameplayAbility_SwitchWeaponAttack::StaticClass());
	}
}

void AZeroGCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AZeroGCharacter,ComboComp);
}


void AZeroGCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (!IsValid(NewController))
	{
		UE_LOG(LogTemp, Warning, TEXT("AZeroGCharacter::PossessedBy NewController is null"));
		return;
	}
	InitAbilityActorInformation();
}

void AZeroGCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	
	InitAbilityActorInformation();
}

void AZeroGCharacter::UnPossessed()
{
	HandleJumpReleased();
	if (auto* Traversal = FindComponentByClass<UTraversalComponent>()) Traversal->CancelTraversal();
	RemoveWeaponAttackContribution();
	Super::UnPossessed();
}


void AZeroGCharacter::InitAbilityActorInformation()
{
	AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	if (!IsValid(PS))
	{
		RemoveWeaponAttackContribution();
		UE_LOG(LogTemp, Warning, TEXT("AZeroGCharacter::PossessedBy PlayerState is null"));
		return;
	}
	
	UAbilitySystemComponent* ASC = PS->AbilitySystemComponent;
	if (!IsValid(ASC))
	{
		RemoveWeaponAttackContribution();
		UE_LOG(LogTemp, Warning, TEXT("AZeroGCharacter::PossessedBy AbilitySystemComponent is null"));
		return;
	}
	// 同一 PlayerState 换 Avatar 时先结清旧角色的武器贡献，避免它延迟结束时扣减新角色的攻击。
	AZeroGCharacter* PreviousAvatar = Cast<AZeroGCharacter>(ASC->GetAvatarActor());
	if (IsValid(PreviousAvatar) && PreviousAvatar != this && PreviousAvatar->WeaponAttackAbilitySystem.Get() == ASC)
	{
		PreviousAvatar->RemoveWeaponAttackContribution();
	}
	ASC->InitAbilityActorInfo(PS, this);
	K2_OnAfterInitAbilityActorInfo();
	if (HasAuthority() && SwitchWeaponAttackAction && !ASC->FindAbilitySpecFromClass(UGameplayAbility_SwitchWeaponAttack::StaticClass()))
	{
		ASC->GiveAbility(FGameplayAbilitySpec(UGameplayAbility_SwitchWeaponAttack::StaticClass(), 1));
	}
	OnAfterInitAbilityActorInfo();
	if (auto* PC = Cast<AZeroGController>(GetController())) PC->RefreshLocalHUD();
	UE_LOG(LogTemp, Verbose, TEXT("After InitAbilityActorInfo"));
}

void AZeroGCharacter::OnAfterInitAbilityActorInfo()
{
	const AZeroGPlayerState* PS = GetPlayerState<AZeroGPlayerState>();
	if (!IsValid(PS) || !IsValid(PS->AbilitySystemComponent) || !IsValid(PS->AttributeSet_PlayerState))
	{
		RemoveWeaponAttackContribution();
		UE_LOG(LogAbilitySystemComponent, Warning, TEXT("玩家属性初始化跳过：PlayerState、ASC 或属性集无效。"));
		return;
	}

	// 重复 possession 或 ActorInfo 刷新不能清掉同一 ASC 已获得的基础成长。
	if (InitializedAttributeAbilitySystem.Get() != PS->AbilitySystemComponent)
	{
		RemoveWeaponAttackContribution();
		if (!IsValid(DefaultAttributeSetDataAsset))
		{
			UE_LOG(LogTemp, Warning, TEXT("玩家属性初始化跳过：未配置默认属性资产。"));
			OnUpdateWeapon();
			return;
		}
		UAttributeSet_PlayerState* AttributeSet = PS->AttributeSet_PlayerState;
		DefaultAttributeSetDataAsset->SetDefaultValueToAttributeSet(AttributeSet);
		AttributeSetBaseValueRecord = FAttributeSet_PlayerStateBaseValueRecord(
			AttributeSet->GetMaxHealth(), AttributeSet->GetAttack(), AttributeSet->GetDefense(), AttributeSet->GetDamageReductionPercent());
		InitializedAttributeAbilitySystem = PS->AbilitySystemComponent;
	}
	OnUpdateWeapon();

	// PR3: TargetData 接收委托不再在 Character 上绑定
	// 引擎 API 是 (SpecHandle, PredictionKey)-keyed 的 AbilityTargetDataSetDelegate 方法，
	// 必须在每次 GA 激活时由该 GA 自己绑定（见 UGameplayAbility_PlayGameplayMontage::ActivateAbility）
}

void AZeroGCharacter::PlayHitSound(const FHitResult& HitResult)
{
	AActor* HitActor = HitResult.GetActor();
	if (!HitActor || HitActor->ActorHasTag(FName("NoStutter")))
	{
		UE_LOG(LogTemp, Verbose, TEXT("PlayHitSound: HitActor is null or has NoStutter tag, skipping hit sound"));
		return;
	}

	const AWeapon* CurrentWeapon = WeaponComp ? WeaponComp->CurrentWeapon : nullptr;
	const EWeaponType CurrentWeaponType = CurrentWeapon ? CurrentWeapon->KongFuData.WeaponType : EWeaponType::None;
	USoundCue* HitPounderSound = nullptr;
	if (const TSoftObjectPtr<USoundCue>* Found = HitSoundMap.Find(CurrentWeaponType))
	{
		HitPounderSound = Found->Get();
	}
	if (!HitPounderSound)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayHitSound: No hit sound found for weapon type %d"), (int32)CurrentWeaponType);
		return;
	}

	UGameplayStatics::PlaySoundAtLocation(GetWorld(), HitPounderSound, HitResult.ImpactPoint);
}

void AZeroGCharacter::AttackPlayStutter(const FHitResult& HitResult)
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!CharacterMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("AttackPlayStutter: Mesh is null"));
		return;
	}

	UAnimInstance* AnimInstance = CharacterMesh->GetAnimInstance();
	if (!AnimInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("AttackPlayStutter: AnimInstance is null"));
		return;
	}

	AActor* HitActor = HitResult.GetActor();
	if (HitActor && HitActor->ActorHasTag(FName("NoStutter")))
	{
		UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: HitActor has NoStutter tag, skipping stutter"));
		return;
	}

	// ★ 若已处于卡刀状态，避免多次命中重复重置计时器导致动画永久卡顿
	if (GetWorldTimerManager().IsTimerActive(StutterTimerHandle))
	{
		UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: already in stutter, skipping"));
		return;
	}

	UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: apply stutter"));
	AnimInstance->Montage_SetPlayRate(AnimInstance->GetCurrentActiveMontage(),
	                                  AttackStutterSettings.MontageStutterPlayRate);

	auto ReturnMontagePlayRate = [AnimInstance, this]()
	{
		UE_LOG(LogTemp, Verbose, TEXT("AttackPlayStutter: restore play rate"));
		AnimInstance->Montage_SetPlayRate(AnimInstance->GetCurrentActiveMontage(),
		                                  AttackStutterSettings.MontagePlayRateInit);
	};

	GetWorldTimerManager().SetTimer(StutterTimerHandle, ReturnMontagePlayRate,
	                                AttackStutterSettings.MontageStutterDuration, false);
}

bool AZeroGCharacter::CanActorBeDamaged_Implementation(const FHitResult& HitResult) const
{
	UAbilitySystemComponent* OwnerAbilitySystemCompRef = GetAbilitySystemComponent();
	if (!OwnerAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: OwnerAbilitySystemCompRef is null!"));
		return false;
	}

	AActor* HitActor = HitResult.GetActor();
	if (!HitActor || !HitActor->GetClass()->ImplementsInterface(UAbilitySystemInterface::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: HitActor is null or does not implement IAbilitySystemInterface!"));
		return false;
	}

	UAbilitySystemComponent* HitActorAbilitySystemCompRef = Cast<IAbilitySystemInterface>(HitActor)->GetAbilitySystemComponent();
	if (!HitActorAbilitySystemCompRef)
	{
		UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: HitActorAbilitySystemCompRef is null!"));
		return false;
	}

	if (!HitActor->ActorHasTag(FName("Enemy")))
	{
		return false;
	}

	const bool bIsDodgeCommon = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgeCommon);
	const bool bIsDodgePerfect = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgePerfect);
	const bool bIsDamageCheck = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_DamageCheck);
	const bool bIsUnbeatable = HitActorAbilitySystemCompRef->HasMatchingGameplayTag(FComboGameplayTag::TAG_Unbeatable);
	
	if (bIsDodgePerfect)
	{
		return false;
	}

	if (bIsDodgeCommon && bIsDamageCheck)
	{
		if (!PerfectDodgeAbilityClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("CanActorBeDamaged_Implementation: PerfectDodgeAbilityClass is null"));
			return false;
		}

		const FGameplayAbilitySpec* AbilitySpec = HitActorAbilitySystemCompRef->FindAbilitySpecFromClass(PerfectDodgeAbilityClass);
		if (!AbilitySpec)
		{
			HitActorAbilitySystemCompRef->GiveAbility(FGameplayAbilitySpec(PerfectDodgeAbilityClass, 1, INDEX_NONE));
		}
		HitActorAbilitySystemCompRef->TryActivateAbilityByClass(PerfectDodgeAbilityClass);
		return false;
	}

	if (bIsUnbeatable)
	{
		return false;
	}

	return true;
}

void AZeroGCharacter::ActorBeDamaged(const FHitResult& HitResult)
{
	const TWeakObjectPtr<ASwordQiProjectile> SwordQi = ActiveSwordQi;
	if (ApplyAttackDamage(HitResult, nullptr, SwordQiHitTargets))
	{
		if (ASwordQiProjectile* Projectile = SwordQi.Get())
		{
			Projectile->ShowBladeContact(HitResult);
		}
	}
}

bool AZeroGCharacter::ApplyAttackDamage(const FHitResult& HitResult,
	const FGameplayEffectSpecHandle* OutgoingDamage, TSharedPtr<FSwordQiHitTargets> HitTargets)
{
	AActor* Target = HitResult.GetActor();
	if (!IsValid(Target) || (HitTargets && HitTargets->Contains(Target)) || !CanActorBeDamaged(HitResult))
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponent();
	const IAbilitySystemInterface* Provider = Cast<IAbilitySystemInterface>(Target);
	UAbilitySystemComponent* TargetASC = Provider ? Provider->GetAbilitySystemComponent() : nullptr;
	if (!SourceASC || !TargetASC || (!OutgoingDamage && !ActorBeDamagedGEClass))
	{
		return false;
	}

	// Reserve before applying the GE in case an effect callback re-enters hit resolution.
	if (HitTargets)
	{
		HitTargets->Add(Target);
	}
	const FActiveGameplayEffectHandle Applied = OutgoingDamage
		? SourceASC->ApplyGameplayEffectSpecToTarget(*OutgoingDamage->Data, TargetASC)
		: SourceASC->ApplyGameplayEffectToTarget(ActorBeDamagedGEClass->GetDefaultObject<UGameplayEffect>(),
			TargetASC, 1, SourceASC->MakeEffectContext());

	if (!Applied.WasSuccessfullyApplied())
	{
		if (HitTargets) HitTargets->Remove(Target);
		return false;
	}

	if (HasAuthority() && Target != this)
	{
		PlayConfirmedHitCameraShake();
	}
	return true;
}

void AZeroGCharacter::ReleaseSwordQi(const FSwordQiSettings& Settings, ECollisionChannel Channel)
{
	if (!HasAuthority() || !Settings.bEnabled || !CurrentAttackSpecHandle.IsValid() ||
		!ActorBeDamagedGEClass || SwordQiHitTargets)
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	// Snapshot attack power and the selected move's multiplier at release.
	FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(ActorBeDamagedGEClass, 1, ASC->MakeEffectContext());
	if (!Spec.IsValid())
	{
		return;
	}

	const FTransform Launch(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation() + FVector(0.f, 0.f, 12.f));
	ASwordQiProjectile* Projectile = GetWorld()->SpawnActorDeferred<ASwordQiProjectile>(
		ASwordQiProjectile::StaticClass(), Launch, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		SwordQiHitTargets = MakeShared<FSwordQiHitTargets>();
		Projectile->Initialize(Settings, Channel, MoveTemp(Spec), SwordQiHitTargets);
		ActiveSwordQi = Projectile;
		Projectile->FinishSpawning(Launch);
	}
}

bool AZeroGCharacter::ApplySwordQiHit(const FHitResult& HitResult, const FGameplayEffectSpecHandle& Damage,
	const TSharedPtr<FSwordQiHitTargets>& HitTargets)
{
	const AActor* Target = HitResult.GetActor();
	return HasAuthority() && Damage.IsValid() && IsValid(Target) && Target->ActorHasTag(TEXT("Enemy")) &&
		ApplyAttackDamage(HitResult, &Damage, HitTargets);
}

void AZeroGCharacter::PlayConfirmedHitCameraShake()
{
	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !HitCameraShakeClass || HitCameraShakeScale <= 0.f)
	{
		return;
	}

	// 一次横扫可能同时命中多个敌人，合并相邻反馈，不影响伤害结算。
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextHitCameraShakeTime)
	{
		return;
	}
	NextHitCameraShakeTime = Now + 0.06;
	Player->ClientStartCameraShake(HitCameraShakeClass, HitCameraShakeScale);
}

void AZeroGCharacter::HandleTraceHitCombined(const FHitResult& HitResult)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AZeroGCharacter::HandleTraceHitCombined);

	// 注：避免使用变量名 Role — AActor::Role 是 TEnumAsByte<ENetRole> 成员，会隐藏类成员
	const ENetRole LocalRole = GetLocalRole();

	// 表现层（卡刀/音效/特效）仅在主控端执行
	//   - 主控客户端（AutonomousProxy）：本地立刻执行，零延迟手感
	//   - 服务器：对 host 玩家也执行（listen server / dedicated server 上 Owner 视角）
	//   - 模拟代理（SimulatedProxy）：不执行，其看到的命中表现由动画通知/后续 multicast 驱动
	if (IsLocallyControlled())
	{
		AActor* HitActor = HitResult.GetActor();
		const bool bNoStutter = HitActor && HitActor->ActorHasTag(FName("NoStutter"));

		// 1. 卡刀手感（仅在非 NoStutter 目标时触发）
		if (!bNoStutter)
		{
			AttackPlayStutter(HitResult);
		}

		// 2. 击中音效
		PlayHitSound(HitResult);

		// 3. 命中视觉特效（蓝图重写 SpawnHitVFX 填 Niagara）
		SpawnHitVFX(HitResult);
	}

	// 4. 伤害结算路径
	//    - 服务器：本地命中直接结算（listen server / dedicated server 上服务器本地检测也触发）
	//    - 主控客户端：通过 GAS TargetData 管道上报命中，由服务器 OnTargetDataReplicated 校验后结算
	if (LocalRole == ROLE_Authority)
	{
		ActorBeDamaged(HitResult);
	}
	else if (LocalRole == ROLE_AutonomousProxy)
	{
		ReportHitToServer(HitResult);
	}
	// SimulatedProxy：不结算伤害，也不上报
}

void AZeroGCharacter::SpawnHitVFX_Implementation(const FHitResult& HitResult)
{
	// 默认空实现，蓝图重写填入 Niagara SpawnSystemAtLocation
	// 保留此钩子是为了让表现层（VFX）与伤害层（GE）解耦，支持后续网络重构
}

// ════════════════════════════════════════════════════════════
// PR3: TargetData 命中上报实现
// ════════════════════════════════════════════════════════════

void AZeroGCharacter::SetCurrentAttackContext(FGameplayAbilitySpecHandle InSpecHandle, FPredictionKey InPredictionKey)
{
	SwordQiHitTargets.Reset();
	ActiveSwordQi.Reset();
	CurrentAttackSpecHandle = InSpecHandle;
	CurrentAttackPredictionKey = InPredictionKey;
}

void AZeroGCharacter::ClearCurrentAttackContext(FGameplayAbilitySpecHandle Handle, const FPredictionKey& PredictionKey)
{
	// A previous montage can finish blending out after its successor has started.
	if (CurrentAttackSpecHandle != Handle || CurrentAttackPredictionKey != PredictionKey)
	{
		return;
	}

	SwordQiHitTargets.Reset();
	ActiveSwordQi.Reset();
	CurrentAttackSpecHandle = FGameplayAbilitySpecHandle();
	CurrentAttackPredictionKey = FPredictionKey();
}

void AZeroGCharacter::ReportHitToServer(const FHitResult& HitResult)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PR3] ReportHitToServer: ASC is null"));
		return;
	}

	// 校验攻击上下文是否有效（GA 激活时缓存）
	if (!CurrentAttackSpecHandle.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[PR3] ReportHitToServer: CurrentAttackSpecHandle invalid — GA context not cached, drop"));
		return;
	}

	// 注：客户端不限频 — 同帧 SweepMulti 命中多目标是合法场景（一次挥剑砍中多个敌人）
	// 防作弊依赖服务器侧 L2（攻击窗口 tag）+ L3（CanActorBeDamaged）+ L4（GA 自然冷却）
	// LastHitReportTime 保留供调试观察，不参与拒绝逻辑
	LastHitReportTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	// 打包 HitResult 为 TargetData
	FGameplayAbilityTargetData_SingleTargetHit* HitData = new FGameplayAbilityTargetData_SingleTargetHit(HitResult);
	FGameplayAbilityTargetDataHandle TargetDataHandle;
	TargetDataHandle.Add(HitData);

	// 创建预测作用域 — 在 ASC 上生成新的 ScopedPredictionKey（仅预测客户端生效）
	// ReportHitToServer 仅在 AutonomousProxy 调用，故 CanGenerateNewKey=true
	// 参考: AbilityTask_WaitTargetData.cpp:554
	FScopedPredictionWindow ScopedPrediction(ASC, true);

	// 通过 GAS 管道上报命中
	// - 2nd param (AbilityOriginalPredictionKey): GA 激活时缓存的 PredictionKey
	// - 5th param (CurrentPredictionKey): ASC 当前的 ScopedPredictionKey（由上面的 scope 生成）
	// 参考: AbilityTask_WaitTargetData.cpp:562
	ASC->CallServerSetReplicatedTargetData(
		CurrentAttackSpecHandle,
		CurrentAttackPredictionKey,
		TargetDataHandle,
		FComboGameplayTag::TAG_TargetData_Hit,
		ASC->ScopedPredictionKey);

	UE_LOG(LogTemp, Verbose, TEXT("[PR3] ReportHitToServer: reported hit actor=%s predkey=%d"),
		*GetNameSafe(HitResult.GetActor()), ASC->ScopedPredictionKey.Current);
}

void AZeroGCharacter::ServerProcessReceivedHit(const FHitResult& HitResult)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AZeroGCharacter::ServerProcessReceivedHit);

	// 服务器权威结算入口 — 由 GA 基类 OnTargetDataReplicated 转发至此
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	// 四层校验（距离/窗口/状态/频率）
	if (!ValidateReceivedHit(HitResult))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[PR3] ServerProcessReceivedHit: validation FAILED for actor=%s"),
			*GetNameSafe(HitResult.GetActor()));
		return;
	}

	// 校验通过 → 服务器权威结算
	ActorBeDamaged(HitResult);
}

bool AZeroGCharacter::ValidateReceivedHit(const FHitResult& HitResult) const
{
	const AActor* HitActor = HitResult.GetActor();
	if (!HitActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PR3] ValidateReceivedHit: L1 HitActor is null"));
		return false;
	}

	// L1 距离容差：攻击者到目标距离 ≤ 武器长度 + NetworkDistanceTolerance
	const float Distance = FVector::Dist(GetActorLocation(), HitActor->GetActorLocation());
	if (Distance > NetworkDistanceTolerance)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[PR3] ValidateReceivedHit: L1 distance fail (%.0f > %.0f)"),
			Distance, NetworkDistanceTolerance);
		return false;
	}

	// L2 攻击窗口：攻击者 ASC 必须持有任一攻击窗口 tag（防止非攻击状态下伪造命中）
	const UAbilitySystemComponent* OwnerASC = GetAbilitySystemComponent();
	if (!OwnerASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PR3] ValidateReceivedHit: L2 OwnerASC is null"));
		return false;
	}
	const bool bInAnyAttackWindow =
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackWindow) ||
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackWindow) ||
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_HeavyAttackWindow) ||
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_KongFuAttackWindow) ||
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialKongFuAttackWindow) ||
		OwnerASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SwitchWeaponAttackWindow);
	if (!bInAnyAttackWindow)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[PR3] ValidateReceivedHit: L2 no attack window tag"));
		return false;
	}

	// L3 目标可伤：重跑 CanActorBeDamaged（完美闪避/无敌等状态由服务器权威判定）
	if (!CanActorBeDamaged(HitResult))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[PR3] ValidateReceivedHit: L3 target not damageable (dodge/invincible)"));
		return false;
	}

	// L4 频率限制已在 ReportHitToServer 客户端侧做过；服务器侧不再重复，避免误杀
	// （服务器本地检测命中的 ActorBeDamaged 不走 ReportHitToServer，所以此处不应再限频）

	return true;
}

void AZeroGCharacter::HandleWeaponChanged()
{
	if (ComboComp)
	{
		const AWeapon* Weapon = WeaponComp->CurrentWeapon;
		ComboComp->ResetKongFuAttackCount();
		ComboComp->UpdateAttackMontage(Weapon ? Weapon->KongFuData.KongFuTypeTag : ComboComp->UnharmedKongFuTag);
		ComboComp->ResetComboState();
	}
	OnUpdateWeapon();
}

void AZeroGCharacter::OnUpdateWeapon()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (WeaponAttackAbilitySystem.Get() != ASC)
	{
		RemoveWeaponAttackContribution();
	}
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();
	if (!IsValid(ASC) || !ASC->HasAttributeSetForAttribute(AttackAttribute))
	{
		return;
	}
	if (ASC->GetAvatarActor() && ASC->GetAvatarActor() != this)
	{
		RemoveWeaponAttackContribution();
		return;
	}

	const AWeapon* CurrentWeapon = IsValid(WeaponComp) ? WeaponComp->CurrentWeapon.Get() : nullptr;
	const float NewWeaponAttack = IsValid(CurrentWeapon) ? CurrentWeapon->GetDamage() : 0.0f;
	const float AttackDelta = NewWeaponAttack - AppliedWeaponAttack;
	WeaponAttackAbilitySystem = ASC;
	AppliedWeaponAttack = NewWeaponAttack;
	if (AttackDelta != 0.0f)
	{
		// 只修改基础值中的武器差额，不能把持续 GE 已计算过的 CurrentValue 再写回基础值。
		ASC->SetNumericAttributeBase(AttackAttribute, ASC->GetNumericAttributeBase(AttackAttribute) + AttackDelta);
	}
}

void AZeroGCharacter::RemoveWeaponAttackContribution()
{
	UAbilitySystemComponent* PreviousASC = WeaponAttackAbilitySystem.Get();
	const float PreviousWeaponAttack = AppliedWeaponAttack;
	WeaponAttackAbilitySystem.Reset();
	AppliedWeaponAttack = 0.0f;
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();
	if (IsValid(PreviousASC) && PreviousWeaponAttack != 0.0f && PreviousASC->HasAttributeSetForAttribute(AttackAttribute))
	{
		PreviousASC->SetNumericAttributeBase(AttackAttribute, PreviousASC->GetNumericAttributeBase(AttackAttribute) - PreviousWeaponAttack);
	}
}

UAbilitySystemComponent* AZeroGCharacter::GetAbilitySystemComponent() const
{
	AZeroGPlayerState* PS = Cast<AZeroGPlayerState>(GetPlayerState());
	if (!IsValid(PS)) return nullptr;
	return PS->AbilitySystemComponent;
}

UComboComponent* AZeroGCharacter::GetComboComponent_Implementation()
{
	return ComboComp;
}

UMotionWarpingComponent* AZeroGCharacter::GetMotionWarpingComponent_Implementation()
{
	return MotionWarpingComponent;
}

UWeaponComponent* AZeroGCharacter::GetWeaponComponent_Implementation()
{
	return WeaponComp;
}

UAttackBoxComponent* AZeroGCharacter::GetAttackBoxComponent_Implementation()
{
	return AttackMotionWarpingBoxComp;
}

UHitDetectionComponent* AZeroGCharacter::GetHitDetectionComponent_Implementation() const
{
	return HitDetectionComp;
}

USkeletalMeshComponent* AZeroGCharacter::InitializeMeshReference_Implementation()
{
	return GetRetargetedMesh() ? GetRetargetedMesh() : GetMesh();
}

void AZeroGCharacter::StoreMontagePlayRate_Implementation(const float& InRate)
{
	IAttackSystemInterface::StoreMontagePlayRate_Implementation(InRate);
	AttackStutterSettings.MontagePlayRateInit = InRate;
}
