// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

#include "ZeroG/Gameplay/Data/MontageData.h"

#include "DataAsset_BossAttack.generated.h"

class UAnimMontage;
struct FStreamableHandle;
/**
 * 我们应该主动为boss K上对应的动作编排，并储存到这个数据资产中，以便boss攻击组件能够直接调用并执行
 */

UCLASS()
class ZEROG_API UDataAsset_BossAttack : public UDataAsset
{
	GENERATED_BODY()
	
public:
	virtual void PostLoad() override;
	virtual void BeginDestroy() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "Boss攻击蒙太奇", Category = "Boss攻击数据资产")
	TArray<FMontagePlayDataOfSoftRef> BossAttackMontagesInfo;
	
	UFUNCTION(BlueprintPure, DisplayName = "随机获取一个动画蒙太奇", Category = "Boss攻击数据资产")
	FMontagePlayDataOfSoftRef GetRandomBossAttackMontagePlayData() const;
	
private:
	void LoadAllMontages();
	void OnMontagesLoaded();

	// Track async request state to avoid duplicated preload requests.
	TSharedPtr<FStreamableHandle> MontageLoadHandle;
	bool bMontagesLoadRequested = false;
	bool bMontagesLoadCompleted = false;
};
