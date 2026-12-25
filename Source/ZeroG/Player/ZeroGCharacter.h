// Copyright ZhaoZining. All Rights Reserved.

/** 声明玩家角色的 GAS 初始化、武器属性更新与战斗命中入口。 */

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Engine/HitResult.h"

#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"

#include "ZeroG/Gameplay/Data/DataAsset_AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Helpers/AttackStutter.h"
#include "ZeroG/Gameplay/Data/MontageData.h"
#include "ZeroG/Gameplay/Data/kongFuData.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"
#include "ZeroG/Gameplay/Interface/ComboCompInterface.h"
#include "ZeroG/Gameplay/Interface/MotionWarpingCompInterface.h"
#include "ZeroG/Gameplay/Interface/WeaponCompInterface.h"
#include "ZeroG/Gameplay/Interface/AttackBoxCompInterface.h"
#include "ZeroG/Gameplay/Interface/HitDetectionCompInterface.h"
#include "ZeroG/Gameplay/Interface/AttackMeshCompInterface.h"

#include "ZeroG/Gameplay/Data/SwordQiSettings.h"
#include "ZeroG/Gameplay/Components/WeaponAttackContribution.h"
#include "ZeroG/Gameplay/Helpers/HitFeedback.h"
#include "ZeroG/Gameplay/Data/OrdinaryHitWindow.h"
#include "ZeroGCharacter.generated.h"

class UAttributeSet_AttackProperty;
class UDataAsset_AttributeSet_PlayerState;
class UAttackBoxComponent;
class UMotionWarpingComponent;
class UWeaponComponent;
class UComboComponent;
class UTraversalComponent;
class ASwordQiProjectile;
class UInputAction;
class UAttributeSet_PlayerState;
class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;
class UHitDetectionComponent;
class USoundCue;
class UCameraShakeBase;
struct FGameplayAbilityTargetDataHandle;

UCLASS()
class ZEROG_API AZeroGCharacter : public APlayerCharacter, public IAbilitySystemInterface, public IAttackSystemInterface,
	public IComboCompInterface,
	public IMotionWarpingCompInterface,
	public IWeaponCompInterface,
	public IAttackBoxCompInterface,
	public IHitDetectionCompInterface,
	public IAttackMeshCompInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AZeroGCharacter();
	
	virtual void PostInitializeComponents() override;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Abilities|Attribute")
	TObjectPtr<USkeletalMeshComponent> RetargetedSkeletalMeshComp; 

	UPROPERTY(EditAnywhere, BlueprintReadWrite,Replicated, Category="Abilities|Combo")
	TObjectPtr<UComboComponent> ComboComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Traversal")
	TObjectPtr<UTraversalComponent> TraversalComp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Abilities|Combo|Weapon")
	TObjectPtr<UWeaponComponent> WeaponComp;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Replicated,Category="Abilities|Combo|Unharmed")
	TObjectPtr<UHitDetectionComponent> HitDetectionComp;

	// 击中音效设置
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TMap<EWeaponType, TSoftObjectPtr<USoundCue>> HitSoundMap;

	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void PlayHitSound(const FHitResult& HitResult);

	/** 命中后只在攻击玩家的镜头播放。设为空可禁用。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combo|Camera")
	TSubclassOf<UCameraShakeBase> HitCameraShakeClass;

	/** 强度设为 0 可关闭命中震动。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Camera", meta = (ClampMin = "0", UIMax = "2"))
	float HitCameraShakeScale = 1.f;

	// 卡刀手感相关设置, 想要某些Actor被攻击不触发卡刀手感，可以在它们的Actor标签里添加"NoStutter"标签
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	FAttackStutterSettings AttackStutterSettings;

	// 不要主动调用它，调试时候用了一下
	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void AttackPlayStutter(const FHitResult& HitResult);
	FAttackStutter AttackStutter;

	/**
	 * 命中视觉特效（飙血/Niagara）。
	 * 表现层：主控客户端本地立刻执行，不等服务器。
	 * 蓝图重写此事件填入 Niagara SpawnSystemAtLocation 即可。
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Combo|Settings")
	void SpawnHitVFX(const FHitResult& HitResult);
	virtual void SpawnHitVFX_Implementation(const FHitResult& HitResult);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TSubclassOf<UGameplayEffect> ActorBeDamagedGEClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo|Settings")
	TSubclassOf<UGameplayAbility> PerfectDodgeAbilityClass;

	UFUNCTION(BlueprintNativeEvent, Category = "Combo|Settings")
	bool CanActorBeDamaged(const FHitResult& HitResult) const;
	bool CanActorBeDamaged_Implementation(const FHitResult& HitResult) const;

	UFUNCTION(BlueprintCallable, Category = "Combo|Settings")
	void ActorBeDamaged(const FHitResult& HitResult);
	void BeginHitWindow(const UObject* Source) { OrdinaryHits.Begin(Source); }
	void EndHitWindow(const UObject* Source) { OrdinaryHits.End(Source); }
	void ReleaseSwordQi(const FSwordQiSettings& Settings, ECollisionChannel Channel);
	bool ApplySwordQiHit(const FHitResult& HitResult, const FGameplayEffectSpecHandle& Damage,
		const TSharedPtr<FSwordQiHitTargets>& HitTargets);

	/** ★ 合并命中回调：一次调用完成卡刀 + 音效 + 伤害，减少委托广播链开销 */
	UFUNCTION()
	void HandleTraceHitCombined(const FHitResult& HitResult);

	// ════════════════════════════════════════════════════════════
	// PR3: TargetData 命中上报（路径 A — GAS 标准管道）
	//   客户端命中 → ReportHitToServer → CallServerSetReplicatedTargetData
	//   服务器   → GA::OnTargetDataReplicated → ServerProcessReceivedHit（攻击段、距离与窗口校验）→ ActorBeDamaged
	// ════════════════════════════════════════════════════════════

	/**
	 * 由 GA 基类在 ActivateAbility 时调用，缓存当前攻击的 SpecHandle 和 PredictionKey。
	 * 命中上报时需要这两者关联到原 GA 的预测上下文，支持服务器回滚/确认。
	 * EndAbility 时会调用 ClearCurrentAttackContext 清空。
	 */
	void SetCurrentAttackContext(FGameplayAbilitySpecHandle InSpecHandle, FPredictionKey InPredictionKey);
	void ClearCurrentAttackContext(FGameplayAbilitySpecHandle Handle, const FPredictionKey& PredictionKey);

	/**
	 * 主控客户端命中后调用，把 FHitResult 打包成 TargetData 通过 GAS 管道发给服务器。
	 * 仅在 AutonomousProxy 调用；服务器命中走 HandleTraceHitCombined 的 Authority 分支直接结算。
	 */
	void ReportHitToServer(const FHitResult& HitResult);

	/**
	 * PR3: 服务器端由 GA 基类 OnTargetDataReplicated 回调转发到此。
	 * 执行攻击段、距离与窗口校验→ 通过则调 ActorBeDamaged。
	 */
	void ServerProcessReceivedHit(const FHitResult& HitResult, FGameplayAbilitySpecHandle Handle,
		const FPredictionKey& Key, uint32 Segment);

	/** 校验单条命中是否合法（攻击段、距离与窗口校验）。返回 true 时允许结算伤害。 */
	bool ValidateReceivedHit(const FHitResult& HitResult) const;

	//用来检测范围内的敌人，进行位移调整
	UPROPERTY(EditDefaultsOnly,BlueprintReadWrite, Category="Abilities|Combo|MotionWarping")
	TObjectPtr<UAttackBoxComponent> AttackMotionWarpingBoxComp;
private:
	UFUNCTION()
	void HandleWeaponChanged();

	FHitFeedback HitFeedback;
	bool ApplyAttackDamage(const FHitResult& HitResult, const FGameplayEffectSpecHandle* OutgoingDamage,
		TSharedPtr<FSwordQiHitTargets> HitTargets);
	FOrdinaryHitWindow OrdinaryHits;
	TSharedPtr<FSwordQiHitTargets> SwordQiHitTargets;
	TWeakObjectPtr<ASwordQiProjectile> ActiveSwordQi;

	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Abilities|Attribute", meta=(AllowPrivateAccess=true))
	TObjectPtr<UDataAsset_AttributeSet_PlayerState> DefaultAttributeSetDataAsset;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Abilities|Attribute", meta=(AllowPrivateAccess=true))
	FAttributeSet_PlayerStateBaseValueRecord AttributeSetBaseValueRecord;

	TWeakObjectPtr<UAbilitySystemComponent> InitializedAttributeAbilitySystem;
	FWeaponAttackContribution WeaponAttack;


#if WITH_DEV_AUTOMATION_TESTS
	friend class FZeroGWeaponAttackContributionTest;
#endif

	// ─── PR3: TargetData 命中上报运行态 ──────────────────
	/** 当前激活攻击 GA 的 SpecHandle，命中上报时关联到 GA 上下文 */
	FGameplayAbilitySpecHandle CurrentAttackSpecHandle;
	/** 当前激活攻击 GA 的 PredictionKey，服务器可据此回滚预测伤害 */
	FPredictionKey CurrentAttackPredictionKey;
	/** 简易频率限制：记录上次命中时间戳（仅调试观察用，不参与拒绝逻辑 — 同帧多目标命中是合法场景） */
	float LastHitReportTime = -1.0f;
	/** 频率限制窗口（秒）— 保留供未来服务器侧限频参考，当前客户端不启用 */
	UPROPERTY(EditAnywhere, Category = "Combo|Network", meta=(AllowPrivateAccess=true))
	float HitReportMinInterval = 0.05f;
	/** 网络距离容差（cm）— 与 MotionWarpingMaxDistance 对齐，加 50% 余量 */
	UPROPERTY(EditAnywhere, Category = "Combo|Network", meta=(AllowPrivateAccess=true))
	float NetworkDistanceTolerance = 150.0f;

protected:
	
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual bool CanStartTraversal() const override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	
	
private:
	UPROPERTY(EditDefaultsOnly, Category = "Input|Combat")
	TObjectPtr<UInputAction> SwitchWeaponAttackAction;

	UPROPERTY(EditDefaultsOnly, Category="Input|Traversal")
	TObjectPtr<UInputAction> TraversalJumpAction;

	void HandleJumpStarted();
	void HandleJumpHeld();
	void HandleJumpReleased();
	bool bJumpHeld = false;
	uint64 JumpStartedFrame = 0;

	void RequestSwitchWeaponAttack();
	void InitAbilityActorInformation();

	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	
	virtual void OnRep_PlayerState() override;

public:
	UFUNCTION(BlueprintImplementableEvent,DisplayName="OnAfterInitAbilityActorInfo", Category="ZeroG|Character")
	void K2_OnAfterInitAbilityActorInfo();
	virtual void OnAfterInitAbilityActorInfo();
	
	/** 在 Game Thread 替换当前 ASC 的武器基础攻击贡献；重复通知不累加，收纳和更换 ASC 会撤销旧贡献，持续 GE 与其他基础属性变化保持生效。 */
	UFUNCTION()
	void OnUpdateWeapon();

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UComboComponent* GetComboComponent_Implementation() override;
	virtual UMotionWarpingComponent* GetMotionWarpingComponent_Implementation() override;
	virtual UWeaponComponent* GetWeaponComponent_Implementation() override;
	virtual UAttackBoxComponent* GetAttackBoxComponent_Implementation() override;
	virtual UHitDetectionComponent* GetHitDetectionComponent_Implementation() const override;
	virtual USkeletalMeshComponent* GetAttackMeshComponent_Implementation() override;
	virtual void StoreMontagePlayRate_Implementation(const float& InRate) override;
	USkeletalMeshComponent* GetRetargetedMesh() const { return RetargetedSkeletalMeshComp; }
};
