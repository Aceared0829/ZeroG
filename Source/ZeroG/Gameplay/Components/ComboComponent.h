// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "Components/ActorComponent.h"

#include "Engine/StreamableManager.h"

#include "ZeroG/Gameplay/Data/DataAsset_DodgeManager.h"
#include "ZeroG/Gameplay/Data/MontageData.h"
#include "ZeroG/Gameplay/Data/kongFuData.h"


#include "ComboComponent.generated.h"

//只同步表现层和交互，具体当前玩家的状态等等交给客户端不同步给其他玩家
//其他玩家只需要看到连击的表现以及命中效果即可

class UDataAsset_ComboOfMontage;
class UDataAsset;
class UGameplayMontage;

/*
预计逻辑大概是这样的，定义一个枚举表示不同的攻击类型
根据不同的攻击类型，触发不同的连击逻辑
轻攻击可以连击好几段，具有连携功能
切手攻击最多连击三段(到时候再添加)，拥有特殊效果，比方说，我们第二段轻功击之后，我们接一个切手击，第一段切手技可以在执行动画的时候
在某个窗口内 某些条件下可以触发什么什么效果，比方说免伤之类的，然后切手攻击也可以连击多段，切手攻击过程中或者切手攻击结束后
可以接回第三段轻攻击
重攻击则是蓄力的，一般不参与连击   动作的话，就是准备动作+重攻击动作
*/




//这是我们的连击系统组件，负责处理连击逻辑
//记录连击次数，管理连击状态等
//具体的输入入口和连击触发逻辑将于AbilitySystem结合实现
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ZEROG_API UComboComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UComboComponent();
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="运动扭曲距离",Category="Combo|Settings")
	TMap<EWeaponType,float> MotionWarpingMaxDistanceMap;
	
	//记录当前的连击状态
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="轻攻击攻击段数",Category="Combo|Data")
	int32 LightAttackCount = 0;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="切手击攻击段数",Category="Combo|Data")
	int32 SpecialAttackCount = 0;
	
	//这个用来单独计算，按时间来清零。
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="武学击攻击段数",Category="Combo|Data")
	int32 KongFuAttackCount = 0;
	
	/*
	 * 是否可以进行轻攻击连击
	 * 比方说，我们现在在执行轻功击的第三段动画(不是最后一段)，
	 */
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="轻攻击是否可以连续",Category="Combo|Data")
	bool bIsLightAttackContinuous = true; 
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="切手击是否可以连续",Category="Combo|Data")
	bool bIsSpecialAttackContinuous = true; 
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,Replicated,DisplayName="当前武学击是否可以连续",Category="Combo|Data")
	bool bIsKongFuAttackContinuous = true;
protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite,DisplayName="闪避动画资源",Category="Combo|Data")
	TSoftObjectPtr<UDataAsset_DodgeManager> DodgeMontageDataAsset;
	
	UPROPERTY(BlueprintReadOnly,DisplayName="当前要播放的闪避动画",Category="Combo|Data")
	FDodgeMontageInfo DodgeMontageInfo;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite,DisplayName="空手时的连击动画数据资源",Category="Combo|Data")
	FGameplayTag UnharmedKongFuTag;
	
	//存储不同武学类型对应的连击动画数据资源,该函数用于在切换武器/武学时更新当前的连击动画数据
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="攻击动画数据资源",Category="Combo|Data")
	TArray<FComboMontagePair> AttackMontageDataAssets;
	
	/*
	 *这个不要Tick调用，每次切换武器/武学之后调用一次就OK了。
	 **/
	UFUNCTION(BlueprintCallable,DisplayName="更新攻击动画蒙太奇",Category="Combo")
	void UpdateAttackMontage(const FGameplayTag& NewKongFuGameplayTag);
	
	/*
	 * 缓存一下当前要播放的连击动画数据，避免每次播放动画都要去数据资源里找一遍，直接从这里拿就好了
	  这个数据在切换武器/武学时更新，UpdateAttackMontage函数会根据当前的武学类型标签来更新这些数据
	 */
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前要播放的轻攻击动画",Category="AnimationsSettings")
	TArray<TObjectPtr<UGameplayMontage>> LightAttackMontagesCurrentToPlay;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前要播放的切手击动画",Category="AnimationsSettings")
	TArray<TObjectPtr<UGameplayMontage>> SpecialAttackMontagesCurrentToPlay;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前要播放的重攻击起手动画",Category="AnimationsSettings")
	TObjectPtr<UGameplayMontage> HeavyAttackStartMontageCurrentToPlay;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前要播放的重攻击蓄力动画",Category="AnimationsSettings")
	TObjectPtr<UGameplayMontage> HeavyAttackChargeMontageCurrentToPlay;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="当前要播放的重攻击释放动画",Category="AnimationsSettings")
	TObjectPtr<UGameplayMontage> HeavyAttackReleaseMontageCurrentToPlay;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="当前要播放的武学技动画",Category="AnimationsSettings")
	TArray<TObjectPtr<UGameplayMontage>> KongFuAttackMontagesCurrentToPlay;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="当前要播放的特殊技动画",Category="AnimationsSettings")
	TObjectPtr<UGameplayMontage> SpecialKongFuAttackMontageCurrentToPlay;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="当前要播放的易武技动画",Category="AnimationsSettings")
	TObjectPtr<UGameplayMontage> SwitchWeaponAttackMontageCurrentToPlay;
	
private:
	//先加载DataAsset，拿到里面的MontageInfo，然后根据MontageInfo加载具体的Montage资源
	void LoadDodgeMontageDataAsset();
	void LoadDodgeMontage();
	void OnMontageLoaded();

	// BeginPlay 异步预加载所有连招 DataAsset 的 BP 类并实例化
	void PreLoadComboAssetClasses();
	// 全部 DataAsset 加载完成后，一次性批量异步加载所有动画资产
	void PreLoadAllAnimationsFromAllAssets();
	// 同步从已实例化的 DataAsset 中拷 UGameplayMontage* 指针到缓存数组
	void ResolveComboCacheFromAsset(UDataAsset_ComboOfMontage* Asset);
	// 收集当前缓存中所有 UGameplayMontage 的 TSoftObjectPtr<UAnimMontage> 并异步加载（兜底）
	void PreLoadAnimationAssets();
	// 直接对已去重的动画路径集合发起异步加载（并行预载用）
	void PreLoadAnimPaths(const TSet<FSoftObjectPath>& AnimPaths);

	/**
	 * Combo 攻击动画预加载句柄，防止 GC 回收已预载的 UAnimMontage 资产。
	 * 覆盖：PreLoadAllAnimationsFromAllAssets、PreLoadAnimationAssets、PreLoadAnimPaths。
	 */
	mutable TSharedPtr<FStreamableHandle> CachedComboStreamableHandle;

	/**
	 * Dodge 闪避动画独立预加载句柄（★ 修复：之前共用 CachedComboStreamableHandle 会被覆盖导致 GC 回收）
	 */
	mutable TSharedPtr<FStreamableHandle> CachedDodgeStreamableHandle;

	// ─── 性能调试 ────────────────────────────────────
	/** 开启预加载状态 HUD */
	UPROPERTY(EditAnywhere, Category = "Combo|Debug")
	bool bShowPreloadDebugHUD = false;

	/** 绘制各子系统就绪状态的调试文本 */
	void DrawPreloadDebugHUD();

	/** BeginPlay 时间戳，用于计算加载耗时 */
	double BeginPlayTimestamp = 0.0;

	/** ★ O(1) 查找：FGameplayTag → DataAsset，替代 UpdateAttackMontage 中的线性遍历 */
	TMap<FGameplayTag, TObjectPtr<UDataAsset_ComboOfMontage>> AttackMontageLookupMap;

	/** 从 AttackMontageDataAssets 构建快速查找表（BeginPlay 时调用） */
	void BuildAttackMontageLookup();

public:
	void ResetComboState();
	void ResetKongFuAttackCount();
};
