// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayMontage.h"
#include "ComboMontage.generated.h"

/**
 * 连招蒙太奇包装器
 *
 * 继承 UGameplayMontage，额外持有连招战斗特有的属性：
 * - MotionWarpingMaxDistance：运动扭曲最大距离（决定攻击追踪敌人的范围）
 * - AttackMontageDamageNum：伤害倍率（武学技等特殊攻击的伤害系数）
 *
 * ★ 数据流向 ★
 * 本类的 UPROPERTY 是「唯一数据源」。
 * 调用 ResolveMontagePlayData() 时，这些值会注入到 FMontagePlayData 中，
 * 覆盖 MontagePlayData 嵌套结构体的默认值，确保 GAS 播放时使用正确的战斗参数。
 *
 * @see UGameplayMontage
 * @see UDataAsset_ComboOfMontage
 */
UCLASS()
class ZEROG_API UComboMontage : public UGameplayMontage
{
	GENERATED_BODY()

public:
	UComboMontage();

	/** 运动扭曲最大距离：攻击时自动接近目标的最大范围（0 = 禁用扭曲） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage|MotionWraping",
		meta=(ClampMin="0.0", UIMin="0.0", UIMax="1000.0"))
	float MotionWarpingMaxDistance = 100.0f;

	/** 伤害倍率：该段攻击的伤害系数（1.0 = 标准伤害） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Montage|Kongfu",
		meta=(ClampMin="0.0", UIMin="0.0", UIMax="10.0"))
	float AttackMontageDamageNum = 1.0f;

	// ── 覆盖基类：注入自身战斗属性 ──
	virtual FMontagePlayData ResolveMontagePlayData() const override;

	// ── 统一的运动扭曲实现（找最近敌人 + 自动接近目标） ──
	virtual void AddMotionWarp_Implementation(AActor* OwnerActor) override;
	virtual void RemoveMotionWarp_Implementation(AActor* OwnerActor) override;
};
