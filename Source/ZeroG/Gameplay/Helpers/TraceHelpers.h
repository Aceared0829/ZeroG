// ZeroG TraceHelpers — 攻击命中检测公共去重逻辑
// 消除 WeaponComponent 与 HitDetectionComponent 中 ~450 行重复代码

#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"

namespace TraceHelpers
{
	/**
	 * 单次命中：去重 + 回调
	 * @param HitResult  检测结果
	 * @param HitSet     本攻击窗口已命中集合（写入去重）
	 * @param HandleFunc 回调 lambda（仅在首次命中时调用）
	 */
	template <typename TFunc>
	FORCEINLINE void ProcessSingleHit(const FHitResult& HitResult, TSet<AActor*>& HitSet, TFunc&& HandleFunc)
	{
		AActor* HitActor = HitResult.GetActor();
		if (HitActor)
		{
			bool bAlreadyInSet = false;
			HitSet.Add(HitActor, &bAlreadyInSet);
			if (!bAlreadyInSet)
			{
				HandleFunc(HitResult);
			}
		}
	}

	/**
	 * 多次命中：去重 + 回调
	 * @param HitResults 检测结果数组
	 * @param HitSet     本攻击窗口已命中集合（写入去重）
	 * @param HandleFunc 回调 lambda（仅在首次命中时调用）
	 */
	template <typename TFunc>
	FORCEINLINE void ProcessMultiHits(const TArray<FHitResult>& HitResults, TSet<AActor*>& HitSet, TFunc&& HandleFunc)
	{
		for (const FHitResult& Hit : HitResults)
		{
			AActor* HitActor = Hit.GetActor();
			if (HitActor)
			{
				bool bAlreadyInSet = false;
				HitSet.Add(HitActor, &bAlreadyInSet);
				if (!bAlreadyInSet)
				{
					HandleFunc(Hit);
				}
			}
		}
	}
}
