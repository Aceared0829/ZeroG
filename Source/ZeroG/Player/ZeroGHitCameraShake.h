#pragma once

#include "Camera/CameraShakeBase.h"
#include "ZeroGHitCameraShake.generated.h"

/** 玩家攻击命中时的短促镜头反馈。 */
UCLASS()
class ZEROG_API UZeroGHitCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UZeroGHitCameraShake(const FObjectInitializer& ObjectInitializer);
};
