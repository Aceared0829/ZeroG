// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MontageData.h"

#include "UObject/Object.h"
#include "GameplayMontage.generated.h"

/**
 * 蒙太奇动画实例包装器（全软引用链路中的中间层）
 *
 * 包装 FMontagePlayDataOfSoftRef 蒙太奇播放数据，提供 MotionWarp（运动扭曲）的生命周期管理。
 * 子类通过重写 AddMotionWarp / RemoveMotionWarp 为具体蒙太奇资产定制扭曲行为。
 *
 * == 软引用加载链路 ==
 * UDataAsset_ComboOfMontage（启动异步加载）
 *   → TSoftObjectPtr<UGameplayMontage>（按需解析）
 *     → FMontagePlayDataOfSoftRef::TSoftObjectPtr<UAnimMontage>（播放时解析）
 *
 * 整条引用链全部使用软引用：DataAsset 加载不触发任何深层资产加载，
 * 只在真正需要播放动画时才解析实际资源，最大化内存效率。
 *
 * @see UDataAsset_ComboOfMontage
 * @see FMontagePlayDataOfSoftRef
 */
UCLASS(Blueprintable, BlueprintType, DisplayName="蒙太奇动画包装器")
class ZEROG_API UGameplayMontage : public UObject
{
	GENERATED_BODY()

public:
	UGameplayMontage();

public:
	/** 蒙太奇播放数据（含动画资产软引用及播放参数） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Montage")
	FMontagePlayDataOfSoftRef MontagePlayData;

	/**
	 * 注册运动扭曲（Motion Warping）
	 *
	 * 在动画播放前调用，根据 MontagePlayData 中的配置添加运动扭曲目标点，
	 * 使角色在播放动画时能够自动调整位移，精准命中目标。
	 * 子类应在此实现具体的扭曲点注册逻辑。
	 */
	UFUNCTION(BlueprintNativeEvent, Category="Ability|Montage")
	void AddMotionWarp(AActor* OwnerActor);
	virtual void AddMotionWarp_Implementation(AActor* OwnerActor);

	/**
	 * 移除运动扭曲（Motion Warping）
	 *
	 * 在动画播放完毕后调用，清理之前注册的运动扭曲点，
	 * 防止扭曲效果残留影响后续动画表现。
	 * 子类应在此实现具体的扭曲点清理逻辑。
	 */
	UFUNCTION(BlueprintNativeEvent, Category="Ability|Montage")
	void RemoveMotionWarp(AActor* OwnerActor);
	virtual void RemoveMotionWarp_Implementation(AActor* OwnerActor);

public:
	/**
	 * 将内部的软引用蒙太奇数据解析为硬引用结构体
	 *
	 * 方便在运行时直接传递给 AbilityTask 播放蒙太奇，
	 * 自动处理 TSoftObjectPtr → 原始指针的转换。
	 *
	 * ★ 子类覆盖点 ★
	 * 子类（如 UComboMontage）应覆盖此方法，在基类解析完成后
	 * 注入自身持有的战斗属性（如 MotionWarpingMaxDistance、AttackMontageDamageNum）。
	 * 基类只负责软→硬引用转换和纯播放参数传递。
	 *
	 * @return 解析后的 FMontagePlayData（若软引用无效则 MontageToPlay 为 nullptr）
	 */
	UFUNCTION(BlueprintPure, Category="Montage")
	virtual FMontagePlayData ResolveMontagePlayData() const;
};
