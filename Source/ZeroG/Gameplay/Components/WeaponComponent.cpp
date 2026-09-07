// Fill out your copyright notice in the Description page of Project Settings.


#include "WeaponComponent.h"

#include "AbilitySystemLog.h"
#include "KismetTraceUtils.h"
#include "TimerManager.h"

#include "Animation/AnimSequence.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"

#include "GameFramework/Character.h"

#include "Net/UnrealNetwork.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Player/ZeroGCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogWeaponComp, Log, All);


// Sets default values for this component's properties
UWeaponComponent::UWeaponComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicated(true);
	
	
	
	//默认忽略自己
	TraceQueryParams.AddIgnoredActor(GetOwner());
	
	InitializeAttachWeaponMeshComp();
	
}


// Called when the game starts
void UWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	
	InitializeAttachWeaponMeshComp();
	//把玩家的插槽全部加载进数组内
	InitializeSocketLocations();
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

void UWeaponComponent::PreGrantWeaponAbilities()
{
	// ★ 已内联到 EnsureAbilitiesPreGranted 中（保留此方法供外部显式调用）
	EnsureAbilitiesPreGranted();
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

	if (Paths.IsEmpty())
	{
		bWeaponsReady = true;
		return;
	}

	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
	TWeakObjectPtr<UWeaponComponent> WeakThis(this);
	Streamable.RequestAsyncLoad(Paths, [WeakThis]()
	{
		if (UWeaponComponent* This = WeakThis.Get())
		{
			// ★ 延迟到下一帧生成武器：避免在异步加载回调中同步 SpawnActor（涉及组件创建、物理初始化）
			// 将重操作从异步队列中剥离，防止污染本应平滑的异步加载帧时间
			if (UWorld* World = This->GetWorld())
			{
				World->GetTimerManager().SetTimerForNextTick([WeakThis]()
				{
					if (UWeaponComponent* This = WeakThis.Get())
					{
						This->LoadWeaponsByDefault();
						This->bWeaponsReady = true;
					}
				});
			}
			else
			{
				This->LoadWeaponsByDefault();
				This->bWeaponsReady = true;
			}
		}
	});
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
	if (!AttachWeaponMeshComp)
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


// Called every frame
void UWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                     FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 隔帧武器射线检测，减少物理查询密度（默认每 2 帧一次）
	if (bIsDoingWeaponTrace)
	{
		if (++WeaponTraceFrameCounter >= WeaponTraceFrameInterval)
		{
			WeaponTraceFrameCounter = 0;
			// PR2: 双端检测 — 服务器（权威结算）+ 主控客户端（本地预测表现）
			// 模拟代理（SimulatedProxy）不执行检测，节省开销
			const ENetRole Role = GetOwner()->GetLocalRole();
			if (Role == ROLE_Authority || Role == ROLE_AutonomousProxy)
			{
				TRACE_CPUPROFILER_EVENT_SCOPE(UWeaponComponent::DoWeaponTrace);
				DoWeaponTrace();
			}
		}
	}
}

//装备武器到手上，传入参数决定是第一把还是第二把
void UWeaponComponent::EquipWeaponToHand(bool bIsFirstWeapon)
{
	//如果当前已经有武器了,就不会触发
	if (CurrentWeapon)
	{
		return;
	}
	EnsureAbilitiesPreGranted();

	if (bIsFirstWeapon == true)
	{
		WillToEquipWeapon = FirstWeapon;
		LastEquippedWeapon = FirstWeapon;
	}
	else
	{
		WillToEquipWeapon = SecondWeapon;
		LastEquippedWeapon = SecondWeapon;
	}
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
	// ★ 能力已在 BeginPlay 预授予，直接激活
	AbilitySystemComp->TryActivateAbilityByClass(HarmedWeaponAbilityClass);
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
	// ★ 能力已在 BeginPlay 预授予，直接激活
	AbilitySystemComp->TryActivateAbilityByClass(UnHarmedWeaponAbilityClass);
}

void UWeaponComponent::HandleTraceHit(const FHitResult& HitResult)
{
	//这里我们直接广播这个事件就好了，具体的伤害评估和效果播放等逻辑都交给蓝图来实现，这样更灵活
	OnTraceHit.Broadcast(HitResult);
	
}

void UWeaponComponent::DoWeaponTrace()
{
	if (!CurrentWeapon) return;
	if (!GetWorld()) return;
	UStaticMeshComponent* const WeaponMesh = CurrentWeapon->GetWeaponMesh();
	if (!WeaponMesh) return;

	const int32 SocketNum = WeaponSocketNames.Num();
	if (SocketNum <= 0) return;

	FName SocketName_Last = WeaponSocketNames[0];
	if (!WeaponMesh->DoesSocketExist(SocketName_Last)) return;

	UpdateWeaponSocketLocation(SocketLocations);

	// ★ SweepMulti 合并优化 ★
	// 1) 静态形状：用一次 Sweep 覆盖刀刃从 Socket_Last 到 Socket_i 的连线
	// 2) 移动补偿：Sweep 本身沿路径检测，替代原来的逐段 (每 5cm) 插值
	for (int32 i = 0; i < SocketNum; ++i)
	{
		const FName SocketName = WeaponSocketNames[i];
		if (!WeaponMesh->DoesSocketExist(SocketName)) continue;

		const FVector CurrentPos = SocketLocations[SocketName];
		const FVector LastPos   = SocketLocations[SocketName_Last];

		// Step 1: 静态形状 sweep — 覆盖刀刃的当前帧位置
		DoWeaponTraceSweep(LastPos, CurrentPos);

		// Step 2: 移动补偿 sweep — 从上帧位置到当前帧位置，覆盖帧间移动
		const FVector* LastFramePosPtr = SocketLocations_LastFrame.Find(SocketName);
		if (LastFramePosPtr)
		{
			DoWeaponTraceSweep(*LastFramePosPtr, CurrentPos);
		}

		SocketName_Last = SocketName;
	}

	SocketLocations_LastFrame = SocketLocations;
}

void UWeaponComponent::DoWeaponTraceSweep(const FVector& Start, const FVector& End)
{
	const FQuat Rot = CurrentWeapon->GetWeaponMesh()->GetComponentRotation().Quaternion();

	auto HandleHit = [this](const FHitResult& Hit)
	{
		HandleTraceHit(Hit);
	};

	switch (WeaponTraceType)
	{
	case ETraceShapeType::LineTrace:
		{
			TArray<FHitResult> HitResults;
			GetWorld()->LineTraceMultiByChannel(HitResults, Start, End, TraceChannel, TraceQueryParams, TraceResponseParams);
			TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, HandleHit);
		}
		break;

	case ETraceShapeType::BoxTrace:
		{
			FCollisionShape Shape = FCollisionShape::MakeBox(CurrentWeapon->HalfSize);
			TArray<FHitResult> HitResults;
			GetWorld()->SweepMultiByChannel(HitResults, Start, End, Rot, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);
			TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, HandleHit);
		}
		break;

	case ETraceShapeType::SphereTrace:
		{
			FCollisionShape Shape = FCollisionShape::MakeSphere(CurrentWeapon->Radius);
			TArray<FHitResult> HitResults;
			GetWorld()->SweepMultiByChannel(HitResults, Start, End, Rot, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);
			TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, HandleHit);
		}
		break;

	case ETraceShapeType::CapsuleTrace:
		{
			FCollisionShape Shape = FCollisionShape::MakeCapsule(CurrentWeapon->Radius, CurrentWeapon->HalfHeight);
			TArray<FHitResult> HitResults;
			GetWorld()->SweepMultiByChannel(HitResults, Start, End, Rot, TraceChannel, Shape, TraceQueryParams, TraceResponseParams);
			TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, HandleHit);
		}
		break;
	}
}

void UWeaponComponent::DoWeaponTraceBase(const FVector& Start, const FVector& End)
{
	switch (TraceNums)
	{
	case ETraceNums::Single:
		switch (WeaponTraceType)
		{
		case ETraceShapeType::LineTrace:
			DoSingleLineWeaponTrace(Start, End);
			break;
		case ETraceShapeType::BoxTrace:
			DoSingleBoxWeaponTrace(Start, End,CurrentWeapon->HalfSize);
			break;
		case ETraceShapeType::SphereTrace:
			DoSingleSphereWeaponTrace(Start, End,CurrentWeapon->Radius);
			break;
		case ETraceShapeType::CapsuleTrace:
			DoSingleCapsuleWeaponTrace(Start, End,CurrentWeapon->Radius,CurrentWeapon->HalfHeight);
			break;
		}
		break;
	case ETraceNums::Multiply:
		switch (WeaponTraceType)
		{
		case ETraceShapeType::LineTrace:
			DoMultiLineWeaponTrace(Start, End);
			break;
		case ETraceShapeType::BoxTrace:
			DoMultiBoxWeaponTrace(Start, End,CurrentWeapon->HalfSize);
			break;
		case ETraceShapeType::SphereTrace:
			DoMultiSphereWeaponTrace(Start, End,CurrentWeapon->Radius);
			break;
		case ETraceShapeType::CapsuleTrace:
			DoMultiCapsuleWeaponTrace(Start, End,CurrentWeapon->Radius,CurrentWeapon->HalfHeight);
			break;
		}
		break;
	}
}


void UWeaponComponent::DoSingleLineWeaponTrace(const FVector& Start, const FVector& End)
{
	FHitResult HitResult;
	bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, Start, End, TraceChannel, TraceQueryParams,
	                                                 TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLineTraceSingle(GetWorld(), Start, End, DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor,
	                         DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoMultiLineWeaponTrace(const FVector& Start, const FVector& End)
{
	TArray<FHitResult> HitResults;
	bool bHit = GetWorld()->LineTraceMultiByChannel(HitResults, Start, End, TraceChannel, TraceQueryParams,
	                                                TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLineTraceMulti(GetWorld(), Start, End, DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor,
	                        DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoSingleBoxWeaponTrace(const FVector& Start, const FVector& End,const FVector& HalfSize)
{
	FHitResult HitResult;
	FCollisionShape Shape = FCollisionShape::MakeBox(HalfSize);
	bool const bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                                   CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                  Quaternion(), TraceChannel, Shape,
	                                                   TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugBoxTraceSingle(GetWorld(), Start, End,
	                        HalfSize,
	                        CurrentWeapon->GetWeaponMesh()->GetComponentRotation(),
	                        DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoMultiBoxWeaponTrace(const FVector& Start, const FVector& End,const FVector& HalfSize)
{
	TArray<FHitResult> HitResults;
	FCollisionShape Shape = FCollisionShape::MakeBox(HalfSize);
	bool const bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                                  CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                 Quaternion(), TraceChannel, Shape,
	                                                  TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugBoxTraceMulti(GetWorld(), Start, End,
	                       HalfSize,
	                       CurrentWeapon->GetWeaponMesh()->GetComponentRotation(),
	                       DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoSingleSphereWeaponTrace(const FVector& Start, const FVector& End,const float& Radius)
{
	FHitResult HitResult;
	FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	bool const bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                                   CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                  Quaternion(), TraceChannel, Shape,
	                                                   TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphereTraceSingle(GetWorld(), Start, End,
	                           Radius,
	                           DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoMultiSphereWeaponTrace(const FVector& Start, const FVector& End,const float& Radius)
{
	TArray<FHitResult> HitResults;
	FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	bool const bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                                  CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                 Quaternion(), TraceChannel, Shape,
	                                                  TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphereTraceMulti(GetWorld(), Start, End,
	                          Radius, DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor,
	                          DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoSingleCapsuleWeaponTrace(const FVector& Start, const FVector& End, const float& Radius,const float& HalfHeight)
{
	FHitResult HitResult;
	FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	bool const bHit = GetWorld()->SweepSingleByChannel(HitResult, Start, End,
	                                                   CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                  Quaternion(), TraceChannel, Shape,
	                                                   TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceSingle(GetWorld(), Start, End,
	                            Radius,
	                            HalfHeight,
	                            DrawDebugTrace, bHit, HitResult, TraceColor, TraceHitColor, DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessSingleHit(HitResult, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::DoMultiCapsuleWeaponTrace(const FVector& Start, const FVector& End, const float& Radius,const float& HalfHeight)
{
	TArray<FHitResult> HitResults;
	FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	bool const bHit = GetWorld()->SweepMultiByChannel(HitResults, Start, End,
	                                                  CurrentWeapon->GetWeaponMesh()->GetComponentRotation().
	                                                                 Quaternion(), TraceChannel, Shape,
	                                                  TraceQueryParams, TraceResponseParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceMulti(GetWorld(), Start, End,
	                           Radius,
	                           HalfHeight, DrawDebugTrace, bHit, HitResults, TraceColor, TraceHitColor,
	                           DrawTime);
#endif

	if (bHit)
	{
		TraceHelpers::ProcessMultiHits(HitResults, ActorsBeHit, [this](const FHitResult& H) { HandleTraceHit(H); });
	}
}

void UWeaponComponent::InitializeSocketLocations()
{
	//初始化所有武器插槽位置为零向量
	for (const auto& SocketName : WeaponSocketNames)
	{
		SocketLocations.Add(SocketName, FVector::ZeroVector);
		SocketLocations_LastFrame.Add(SocketName, FVector::ZeroVector);
	}
	//首次更新所有武器插槽位置
	UpdateAllSocketLocations();
}

void UWeaponComponent::UpdateWeaponSocketLocation(TMap<FName, FVector>& SocketLocationMap)
{
	//确保当前武器存在
	if (!CurrentWeapon) return;
	for (auto& [SocketName, Location] : SocketLocationMap)
	{
		Location = CurrentWeapon->GetWeaponMesh()->GetSocketLocation(SocketName);
	}
}

void UWeaponComponent::UpdateAllSocketLocations()
{
	//确保当前武器存在
	if (!CurrentWeapon) return;
	UpdateWeaponSocketLocation(SocketLocations);
	UpdateWeaponSocketLocation(SocketLocations_LastFrame);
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

