// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "GameplayAbilitySpecHandle.h"

#include "Components/ActorComponent.h"

#include "Engine/HitResult.h"

#include "Kismet/KismetSystemLibrary.h"

#include "Engine/World.h"
#include "Engine/EngineTypes.h"

#include "ZeroG/Gameplay/Data/MontageData.h"
#include "ZeroG/Gameplay/Data/TraceData.h"
#include "ZeroG/Gameplay/Data/kongFuData.h"
#include "ZeroG/Gameplay/Helpers/TraceHelpers.h"

#include "WeaponComponent.generated.h"

class UGameplayAbility_Dodge;
class UAnimSequence;
class UGameplayAbility;
class AZeroGCharacter;

class AWeapon;
struct FSwordQiSettings;
class UNiagaraComponent;
class UNiagaraSystem;
struct FStreamableHandle;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ZEROG_API UWeaponComponent : public UActorComponent
{
	GENERATED_BODY()
private:
	UPROPERTY(BlueprintReadOnly,Category="WeaponTrace", meta=(AllowPrivateAccess=true))
	USkeletalMeshComponent* AttachWeaponMeshComp;
public:
	// Sets default values for this component's properties
	UWeaponComponent();

	/////////////////////////////////////////////////////////////////
	
	//我们要检测的武器插槽名称数组，用于射线检测
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Settings")
	TArray<FName> WeaponSocketNames;
	
	//射线检测类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Settings")
	ETraceShapeType WeaponTraceType = ETraceShapeType::LineTrace;
	
	//检测通道类型
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="WeaponTrace|Settings")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;
	
	FCollisionQueryParams TraceQueryParams;
	FCollisionResponseParams TraceResponseParams;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="WeaponTrace|Settings")
	ETraceNums TraceNums = ETraceNums::Single;

	/////////////////////////////////////////////////////////////////////////////////////
	
	//Debug信息
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Debug")
	bool bShowWeaponTraceDebug = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Debug")
	TEnumAsByte<EDrawDebugTrace::Type> DrawDebugTrace;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Debug")
	FLinearColor TraceColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Debug")
	FLinearColor TraceHitColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Debug")
	float DrawTime;
	
protected:
	virtual void BeginPlay() override;
	//初始化要绑定的骨骼网格体引用
	void InitializeAttachWeaponMeshComp();
	//默认加载武器
	void LoadWeaponsByDefault();
public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponEquipment")
	TSubclassOf<AWeapon> FirstWeaponClass;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="WeaponEquipment")
	TObjectPtr<AWeapon> FirstWeapon;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponEquipment")
	TSubclassOf<AWeapon> SecondWeaponClass;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="WeaponEquipment")
	TObjectPtr<AWeapon> SecondWeapon;
	
	//当前想要装备的武器，可能是第一把，也可能是第二把，或者是空的（卸下武器）
	UPROPERTY(BlueprintReadWrite, Category = "WeaponEquipment")
	TObjectPtr<AWeapon> WillToEquipWeapon;
	
	//射线检测检测的是这个武器
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "WeaponEquipment")
	TObjectPtr<AWeapon> CurrentWeapon;

	/** 上一次持有的武器（用于空手状态易武技判断该切哪把） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WeaponEquipment")
	TObjectPtr<AWeapon> LastEquippedWeapon;

public:
	UPROPERTY(BlueprintAssignable, Category = "WeaponTrace")
	FOnTraceHitDelegate OnTraceHit;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	TSubclassOf<UGameplayAbility> HarmedWeaponAbilityClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace")
	TSubclassOf<UGameplayAbility> UnHarmedWeaponAbilityClass;

	/** 武器射线检测间隔（帧数），默认 2 帧一次，减少物理查询密度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WeaponTrace|Performance", meta = (ClampMin = "1", ClampMax = "4"))
	int32 WeaponTraceFrameInterval = 2;
	
	bool bOnUsingWeapon = false;
	
	UPROPERTY(BlueprintAssignable)
	FOnUpdateWeaponDelegate OnUpdateWeapon;
	
	//我们的武器装备和卸下函数，手动控制
	UFUNCTION(BlueprintCallable, Category = "WeaponEquipment")
	void EquipWeaponToHand(bool bIsFirstWeapon);
	
	UFUNCTION(BlueprintCallable, Category = "WeaponEquipment")
	void UnequipCurrentWeapon();

	/** 动画通知和易武技共享的装备提交入口。 */
	bool CommitWeaponChange(AWeapon* Target);

	UFUNCTION(BlueprintSetter)
	void SetWeaponTraceActive(bool bActive);

	/** Starts a trace window with the optional effects authored on its montage notify. */
	void BeginWeaponTrace(UNiagaraSystem* SwingEffect, UNiagaraSystem* ImpactEffect, float ImpactScale);
	void ReleaseSwordQi(const FSwordQiSettings& Settings);


	UFUNCTION(BlueprintCallable, Category = "WeaponTrace|Effects")
	void PlayTraceHitEffect(const FHitResult& HitResult);
	
	
	UFUNCTION(BlueprintCallable, Category = "WeaponTrace")
	void HandleTraceHit(const FHitResult& HitResult);

	
private:
	
	UFUNCTION()
	void DoWeaponTrace();

public:
	/*
	 **武器射线检测到的所有被击中物体，用于伤害评估
	*思路就是每帧射线检测么，然后，每次通过动画通知状态开启的时候，先清空一下这个数组
	*每帧检测的的角色，在这个TArray里面查询是否存在，存在就不添加，不存在在执行完OnWeaponTraceHit广播后添加进去
	*避免一次检测，角色收到多次伤害
	*/
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category="DamageAssessment")
	TSet<AActor*> ActorsBeHit;
	
private:
	// 按插槽顺序保留上一帧位置，攻击窗口内复用查询缓冲。
	TArray<FVector> PreviousSocketLocations;
	TArray<FHitResult> TraceHits;
	bool bTracing = false;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ActiveSwingEffect;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ActiveImpactEffect;

	float ActiveImpactScale = 1.f;
	bool bSwordQiTrace = false;
	void UpdateWeaponTraceState(bool bActive);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayTraceImpact(UNiagaraSystem* Effect, FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction, float Scale);


public:
	
	UPROPERTY(VisibleAnywhere, BlueprintSetter=SetWeaponTraceActive, Category="WeaponTrace")
	bool bIsDoingWeaponTrace = false;
	
	void UpdateAllSocketLocations();
	USkeletalMeshComponent* GetAttachWeaponMeshComp() const { return AttachWeaponMeshComp; }
	
	UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Anim",meta=(AllowPrivateAccess=true))
	TMap<EWeaponType,TSoftObjectPtr<UAnimSequence>> WeaponIdleAnimMap;
	
	UFUNCTION(BlueprintCallable, Category = "Anim",meta=(BlueprintThreadSafe))
	UAnimSequence* GetWeaponIdleAnimByCurrentWeapon() const;
	
	UFUNCTION(BlueprintCallable, Category = "Anim",meta=(BlueprintThreadSafe))
	bool UsingWeapon() const;

private:
	// Traversal changes the visual socket only. Combat ownership and stats stay unchanged.
	void SetTraversalGrip(bool bStow);
	void UpdateGripBlend(float DeltaTime);
	TWeakObjectPtr<AWeapon> StowedWeapon;
	TWeakObjectPtr<AWeapon> BlendingWeapon;
	FTransform GripStart;
	float GripAlpha = 1.f;

	void PreLoadWeaponsAsync();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	// 持有加载句柄，避免切换武器或 GC 后动画蓝图只能读到空的软引用。
	TSharedPtr<FStreamableHandle> WeaponPreloadHandle;
	/** 确保武器能力已预授予（懒初始化，首次 Equip/Unequip 时触发） */
	void EnsureAbilitiesPreGranted();
	bool bWeaponAbilitiesPreGranted = false;
	FGameplayAbilitySpecHandle CachedHarmedWeaponHandle;
	FGameplayAbilitySpecHandle CachedUnHarmedWeaponHandle;

	/** 武器射线检测帧计数器（隔帧检测） */
	int32 WeaponTraceFrameCounter = 0;
	
};
